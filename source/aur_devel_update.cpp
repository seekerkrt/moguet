#include "aur_rpc.hpp"
#include "local_package_metadata.hpp"
#include "process.hpp"
#include "srcinfo_source_metadata.hpp"
#include "trusted_git.hpp"
#include "trusted_git_process_policy.hpp"
#include <curl/curl.h>
#include <fcntl.h>
#include <chrono>
#include <limits>
#include <string_view>
#include <utility>
#include "aur_devel_update.hpp"
#include "git_remote_revision_observer.hpp"
#include "app_config.hpp"
#include "devel_tracking_bootstrap.hpp"
#include <unistd.h>
#include "package_identifier.hpp"
#include "system_source_upgrade.hpp"
#include <algorithm>
#include <set>
#include <unordered_map>

namespace {
#ifdef MOGUET_ENABLE_AUR_DEVEL_UPDATE_TEST_HOOKS
std::optional<PacmanDatabasePaths> test_paths;
AurDevelRefinementTestHooks refinement_hooks;
#endif
struct InstalledGroups {
    std::unordered_map<std::string_view, std::vector<const std::string*>> children;
    bool complete = true;
};

DevelPackageAssessment assess(const PackageBaseIdentity& base, const std::string& child,
                              const InstalledPackageStateSnapshot& inventory, const InstalledGroups* groups) {
    DevelPackageAssessmentTarget target{base, {}, devel_suffix_candidate_kind(base.package_base()).has_value() || devel_suffix_candidate_kind(child).has_value()};
    target.selected_child = child;
    const auto append_child = [&](const std::string& name) {
        target.installed_children.push_back(PackageChildIdentity::make(base, name));
        target.known_devel_context = target.known_devel_context || devel_suffix_candidate_kind(name).has_value();
    };
    bool complete = true;
    if(groups) {
        complete = groups->complete;
        const auto& names = groups->children.at(base.package_base());
        target.installed_children.reserve(names.size());
        for(const auto* name : names)
            append_child(*name);
    } else {
        for(const auto& [name, installed] : inventory) {
            if(!installed.package_base.value()) {
                complete = false;
                continue;
            }
            if(*installed.package_base.value() == base.package_base()) append_child(name);
        }
    }
    const auto found = inventory.find(child);
    if(!complete || found == inventory.end() || !found->second.package_base.value() ||
       *found->second.package_base.value() != base.package_base()) {
        DevelPackageAssessment result;
        result.issue = DevelPackageAssessmentIssue::InvalidTarget;
        return result;
    }
#ifdef MOGUET_ENABLE_AUR_DEVEL_UPDATE_TEST_HOOKS
    if(refinement_hooks.target) refinement_hooks.target(target);
#endif
    return assess_current_devel_package(target);
}
std::filesystem::path comparable_path(std::filesystem::path path) {
    if(path != path.root_path() && !path.has_filename()) path = path.parent_path();
    return path;
}
PacmanDatabasePaths configured_database_paths() {
#ifdef MOGUET_ENABLE_AUR_DEVEL_UPDATE_TEST_HOOKS
    if(test_paths) return *test_paths;
#endif
    return resolve_pacman_database_paths();
}
AurDevelUpdateContextObservation observe_context() {
#ifdef MOGUET_ENABLE_AUR_DEVEL_UPDATE_TEST_HOOKS
    if(refinement_hooks.context) return refinement_hooks.context();
#endif
    AurDevelUpdateContextObservation out;
    out.configured_paths = configured_database_paths();
    out.trusted_world = resolve_trusted_installed_database_world();
    const auto* world = std::get_if<InstalledDatabaseWorld>(&*out.trusted_world);
    if(world && comparable_path(out.configured_paths.root_dir) == comparable_path(world->root_directory) &&
       comparable_path(out.configured_paths.db_path) == comparable_path(world->database_path))
        out.installed_inventory = snapshot_installed_package_states(out.configured_paths);
    return out;
}
InstalledPackageStateSnapshot inventory() {
    auto context = observe_context();
    if(!context.installed_inventory) throw std::runtime_error("AUR devel assessment requires the configured inventory to match the trusted system DB world.");
    if(const auto* failure = std::get_if<PackageMetadataFailure>(&*context.installed_inventory)) throw PackageMetadataError(*failure);
    return std::get<InstalledPackageStateSnapshot>(std::move(*context.installed_inventory));
}
} // namespace

std::vector<AurDevelUpdateObservation> refine_aur_devel_updates(AurUpdatePlan& plan) {
    const auto eligible = [](const auto& e) {
        return e.classification == AurUpdateClassification::UpToDate && e.aur_package && e.installed_name == e.aur_package->aur_name &&
               (e.aur_package->version_relation == AurVersionRelation::SameAsInstalled || e.aur_package->version_relation == AurVersionRelation::OlderThanInstalled);
    };
    const auto eligible_count = std::count_if(plan.entries.begin(), plan.entries.end(), eligible);
    if(eligible_count == 0) return {};
    const auto context = std::make_shared<AurDevelUpdateContextObservation>(observe_context());
    const auto* installed = context->installed_inventory ? std::get_if<InstalledPackageStateSnapshot>(&*context->installed_inventory) : nullptr;
    // A few direct scans cost less than indexing the entire snapshot.
    constexpr int DIRECT_SCAN_LIMIT = 5;
    // Views borrow remote.package_base from the plan. Only assessment fields change below.
    // Child pointers borrow immutable snapshot map keys. These groups die before context.
    InstalledGroups groups;
    const bool grouped = installed && eligible_count > DIRECT_SCAN_LIMIT;
    if(grouped) {
        // Keep identity validation in entry order, even for an incomplete snapshot.
        for(const auto& entry : plan.entries) {
            if(eligible(entry)) groups.children.try_emplace(entry.aur_package->package_base);
        }
        for(const auto& [name, metadata] : *installed) {
            const auto* key = metadata.package_base.value();
            if(!key)
                groups.complete = false;
            else if(auto it = groups.children.find(*key); it != groups.children.end())
                it->second.push_back(&name);
        }
    }
    std::vector<AurDevelUpdateObservation> observations;
    observations.reserve(plan.entries.size());
    for(std::size_t index = 0; index < plan.entries.size(); ++index) {
        auto& entry = plan.entries[index];
        if(!eligible(entry)) continue; // RPC-newer wins without a Git query.
        const auto& remote = *entry.aur_package;
        require_valid_package_name(remote.package_base);
        const auto base = PackageBaseIdentity::make(PackageSourceIdentity::aur(
                                                        SourceLocationIdentity::known_git_remote("https://aur.archlinux.org/" + remote.package_base + ".git")),
                                                    remote.package_base);
        auto observed = std::make_shared<DevelPackageAssessment>();
        if(installed && entry.installed_name == remote.aur_name)
            *observed = assess(base, entry.installed_name, *installed, grouped ? &groups : nullptr);
        else
            observed->issue = DevelPackageAssessmentIssue::InvalidTarget;
        entry.devel_assessment = observed->assessment;
        entry.devel_assessment_origin = AurDevelAssessmentOrigin::CurrentObservation;
        observations.push_back({index, std::move(observed), context});
    }
    return observations;
}
AurUpdateQueryResult query_registered_aur_devel_update(const PackageBaseIdentity& base, const std::string& child, AurUpdateQueryPolicy policy) {
    require_valid_package_name(child);
    const auto expected = PackageBaseIdentity::make(PackageSourceIdentity::aur(SourceLocationIdentity::known_git_remote(
                                                        "https://aur.archlinux.org/" + base.package_base() + ".git")),
                                                    base.package_base());
    if(base != expected) throw std::runtime_error("Registered AUR source identity differs from the canonical AUR source.");
    const InstalledPackageMetadata installed = [&] {
        if(policy == AurUpdateQueryPolicy::TrackingEnabled) {
            const auto installed_inventory = inventory();
            const auto found = installed_inventory.find(child);
            if(found == installed_inventory.end()) throw std::runtime_error("Registered AUR update target is not installed.");
            return found->second;
        }
        if(policy != AurUpdateQueryPolicy::VersionOnly) throw std::logic_error("Unknown AUR update query policy.");
        // Version-only queries need the configured installed version, not the
        // trusted P/I/R tracking observation world.
        auto session = PackageMetadataSession::open(configured_database_paths());
        auto observed = session.query_installed_package(child);
        if(const auto* failure = std::get_if<PackageMetadataFailure>(&observed)) throw PackageMetadataError(*failure);
        const auto* package = std::get_if<InstalledPackageMetadata>(&observed);
        if(!package) throw std::runtime_error("Registered AUR update target is not installed.");
        return *package;
    }();
    auto query = query_aur_updates_for_foreign_inventory({installed}, policy);
    if(query.plan.entries.size() != 1 || (query.plan.entries.front().aur_package && query.plan.entries.front().aur_package->package_base != base.package_base()))
        throw std::runtime_error("Registered AUR update target/source correlation failed.");
    return query;
}

#ifdef MOGUET_ENABLE_AUR_DEVEL_UPDATE_TEST_HOOKS
void set_aur_devel_refinement_test_hooks(AurDevelRefinementTestHooks hooks) {
    refinement_hooks = std::move(hooks);
}
void set_aur_devel_update_database_paths_for_test(std::optional<PacmanDatabasePaths> paths) {
    test_paths = std::move(paths);
}
#endif

std::vector<RegisteredAurDevelObservation> observe_registered_aur_devel_updates(const SystemSourceUpgradeProjectionAuthority& prepared, AurUpdateQueryPolicy policy) {
    std::vector<RegisteredAurDevelObservation> result;
    const auto eligible = [](const auto& work) { return work.source().source_kind == SourceBuildSourceKind::Aur && work.only_if_updated(); };
    if(std::none_of(prepared.source_work_items().begin(), prepared.source_work_items().end(), eligible)) return result;
    // OFF preserves the existing source/version and system baseline projection.
    // It adds no tracking projection or tracking context observation.
    if(policy == AurUpdateQueryPolicy::VersionOnly) return result;
    if(policy != AurUpdateQueryPolicy::TrackingEnabled) throw std::logic_error("Unknown AUR update query policy.");
    const auto installed = inventory();
    for(const auto& work : prepared.source_work_items()) {
        if(!eligible(work)) continue;
        if(work.required_targets().size() != 1) throw std::logic_error("Registered AUR projection has no singular child context.");
        const auto& child = work.required_targets().front().package_name;
        if(!installed.contains(child)) continue; // Existing explicit new-source intent remains conditional.
        const auto& base_name = work.checkout_package_base();
        const auto base = PackageBaseIdentity::make(PackageSourceIdentity::aur(SourceLocationIdentity::known_git_remote("https://aur.archlinux.org/" + base_name + ".git")), base_name);
        RegisteredAurDevelObservation observed{work.source().original_preference_index, child, base_name, query_registered_aur_devel_update(base, child, policy), {}};
        const auto& entry = observed.query.plan.entries.front();
        AurUpdateExecutionIssue issue;
        issue.package_name = child;
        issue.package_base = base_name;
        switch(project_aur_update_effective_state(entry)) {
            case AurUpdateEffectiveState::UpdateAvailable:
            case AurUpdateEffectiveState::UpToDate: break;
            case AurUpdateEffectiveState::RequiresCheck:
                issue.reason = AurUpdateExecutionReason::DevelRequiresCheck;
                issue.devel_requires_check_reason = *entry.devel_assessment.requires_check_reason();
                issue.diagnostic = "Devel package requires explicit review/rebuild confirmation; dry-run does not authorize a build.";
                break;
            case AurUpdateEffectiveState::Unknown:
                issue.reason = AurUpdateExecutionReason::DevelObservationUnknown;
                issue.diagnostic = "Devel Git observation failed; no automatic build.";
                break;
            case AurUpdateEffectiveState::Unsupported:
                issue.reason = AurUpdateExecutionReason::DevelUnsupported;
                issue.diagnostic = "Devel automatic update is unsupported.";
                break;
            case AurUpdateEffectiveState::VersionComparisonUnavailable:
                issue.reason = AurUpdateExecutionReason::VersionComparisonUnavailable;
                issue.diagnostic = "AUR version comparison unavailable.";
                break;
            default:
                issue.reason = AurUpdateExecutionReason::AurMetadataUnavailable;
                issue.diagnostic = "AUR update metadata unavailable.";
                break;
        }
        if(issue.reason != AurUpdateExecutionReason::None) observed.issues.push_back(std::move(issue));
        result.push_back(std::move(observed));
    }
    return result;
}

AurDevelUpdateContextObservation observe_aur_devel_update_context() {
    return observe_context();
}

void observe_aur_devel_bootstrap_candidates(AurUpdateQueryResult& query, const AppConfig& config) {
    if(!config.user_config.updates.devel || config.no_confirm || config.user_config.review.diff != ReviewPolicy::Prompt || isatty(STDIN_FILENO) != 1) return;
    std::set<std::string> observed_bases;
    for(const auto& observation : query.devel_observations) {
        if(observation.plan_index >= query.plan.entries.size() || !observation.evidence || !observation.context) continue;
        const auto& entry = query.plan.entries[observation.plan_index];
        if(entry.bootstrap || !is_initial_devel_bootstrap_observation(entry, *observation.evidence)) continue;
        const auto& base_name = entry.aur_package->package_base;
        if(!observed_bases.insert(base_name).second) continue;
        const auto* inventory = observation.context->installed_inventory
                                    ? std::get_if<InstalledPackageStateSnapshot>(&*observation.context->installed_inventory)
                                    : nullptr;
        if(!inventory || std::any_of(query.plan.entries.begin(), query.plan.entries.end(), [&](const auto& target) {
               if(!target.aur_package || target.aur_package->package_base != base_name) return false;
               const auto child = inventory->find(target.installed_name);
               return target.installed_name != target.aur_package->aur_name || child == inventory->end() ||
                      !child->second.package_base.value() || *child->second.package_base.value() != base_name;
           })) continue;
        const auto base = PackageBaseIdentity::make(PackageSourceIdentity::aur(
                                                        SourceLocationIdentity::known_git_remote("https://aur.archlinux.org/" + base_name + ".git")),
                                                    base_name);
        std::vector<PackageChildIdentity> packages;
        std::vector<std::size_t> indices;
        for(std::size_t index = 0; index < query.devel_observations.size(); ++index) {
            const auto& candidate = query.devel_observations[index];
            if(candidate.plan_index >= query.plan.entries.size() || !candidate.evidence || !candidate.context) continue;
            const auto& target = query.plan.entries[candidate.plan_index];
            if(target.aur_package && target.aur_package->package_base == base_name &&
               is_initial_devel_bootstrap_observation(target, *candidate.evidence)) {
                packages.push_back(PackageChildIdentity::make(base, target.installed_name));
                indices.push_back(index);
            }
        }
        const auto trial = observe_devel_tracking_bootstrap(packages);
        if(const auto* available = std::get_if<std::shared_ptr<const DevelTrackingBootstrapTrial>>(&trial)) {
            const auto& group = (*available)->installed_group();
            if(std::any_of(query.plan.entries.begin(), query.plan.entries.end(), [&](const auto& target) {
                   return target.aur_package && target.aur_package->package_base == base_name &&
                          (target.installed_name != target.aur_package->aur_name || !group.contains(target.installed_name));
               })) continue;
        }
        for(const auto index : indices) {
            auto& candidate = query.devel_observations[index];
            auto& target = query.plan.entries[candidate.plan_index];
            candidate.bootstrap_unavailable.reset();
            if(const auto* unavailable = std::get_if<DevelTrackingBootstrapUnavailable>(&trial))
                candidate.bootstrap_unavailable = *unavailable;
            if(const auto* available = std::get_if<std::shared_ptr<const DevelTrackingBootstrapTrial>>(&trial)) {
                const auto* child = (*available)->selected_child(target.installed_name);
                if(child && child->installed.version().full_version() &&
                   *child->installed.version().full_version() == target.installed_version)
                    target.bootstrap = *available;
                else
                    candidate.bootstrap_unavailable = DevelTrackingBootstrapUnavailable{DevelTrackingBootstrapUnavailableReason::ObservationChanged};
            }
        }
    }
}


namespace {
using Reason = DevelTrackingBootstrapUnavailableReason;
constexpr std::size_t MAX_RECIPE_METADATA = 256 * 1024;
constexpr std::size_t MAX_RECIPE_HEAD_OUTPUT = 256;

struct Descriptor {
    int value;
    ~Descriptor() {
        if(value >= 0) static_cast<void>(::close(value));
    }
};

struct RecipeObservation {
    SourceRevisionIdentity revision;
    std::string srcinfo;
};
using RecipeObservationResult = std::variant<RecipeObservation, DevelTrackingBootstrapUnavailable>;

std::variant<SourceRevisionIdentity, DevelTrackingBootstrapUnavailable> parse_recipe_head(
    const BoundedCapturedProcessResult& observed) {
    if(observed.cancellation_signal) throw GitObservationCancelled(observed);
    if(std::holds_alternative<BoundedProcessTimedOut>(observed.outcome))
        return DevelTrackingBootstrapUnavailable{Reason::RecipeHeadTimedOut};
    if(std::holds_alternative<BoundedProcessCaptureLimitExceeded>(observed.outcome) || observed.output.size() > MAX_RECIPE_HEAD_OUTPUT)
        return DevelTrackingBootstrapUnavailable{Reason::RecipeHeadOutputLimitExceeded};
    const auto* exited = std::get_if<BoundedProcessExited>(&observed.outcome);
    if(!exited || exited->exit_code != 0) return DevelTrackingBootstrapUnavailable{Reason::RecipeHeadProcessFailed};
    if(observed.output.empty()) return DevelTrackingBootstrapUnavailable{Reason::RecipeHeadMalformed};

    // AUR recipe trial only: every complete record must name the same exact
    // HEAD/OID. Do not relax #475's authoritative upstream duplicate rejection.
    std::optional<SourceRevisionIdentity> unique;
    std::string_view remaining = observed.output;
    while(!remaining.empty()) {
        const auto newline = remaining.find('\n');
        if(newline == std::string_view::npos) return DevelTrackingBootstrapUnavailable{Reason::RecipeHeadMalformed};
        const auto line = remaining.substr(0, newline);
        const auto tab = line.find('\t');
        if(tab == std::string_view::npos || line.substr(tab) != "\tHEAD")
            return DevelTrackingBootstrapUnavailable{Reason::RecipeHeadMalformed};
        try {
            const auto revision = SourceRevisionIdentity::git_commit(std::string(line.substr(0, tab)));
            if(unique && *unique != revision) return DevelTrackingBootstrapUnavailable{Reason::RecipeHeadConflicting};
            unique = revision;
        } catch(const std::invalid_argument&) {
            return DevelTrackingBootstrapUnavailable{Reason::RecipeHeadMalformed};
        }
        remaining.remove_prefix(newline + 1);
    }
    return *unique;
}

#ifdef MOGUET_ENABLE_DEVEL_TRACKING_BOOTSTRAP_TEST_HOOKS
DevelTrackingBootstrapTestHooks g_bootstrap_hooks;
#endif

std::size_t receive_metadata(void* bytes, std::size_t size, std::size_t count, void* context) noexcept {
    auto& out = *static_cast<std::string*>(context);
    if(size != 0 && count > std::numeric_limits<std::size_t>::max() / size) return 0;
    const auto length = size * count;
    if(length > MAX_RECIPE_METADATA - out.size()) return 0;
    try {
        out.append(static_cast<char*>(bytes), length);
    } catch(...) {
        return 0;
    }
    return length;
}

RecipeObservationResult observe_recipe(const PackageChildIdentity& package) {
#ifdef MOGUET_ENABLE_DEVEL_TRACKING_BOOTSTRAP_TEST_HOOKS
    if(g_bootstrap_hooks.recipe) {
        const auto result = g_bootstrap_hooks.recipe(package);
        if(!result) return DevelTrackingBootstrapUnavailable{Reason::RecipeUnavailable};
        return RecipeObservation{result->revision, result->srcinfo};
    }
#endif
    Descriptor directory{::open("/", O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW)};
    Descriptor input{::open("/dev/null", O_RDONLY | O_CLOEXEC | O_NOFOLLOW)};
    if(directory.value < 0 || input.value < 0) return DevelTrackingBootstrapUnavailable{Reason::RecipeHeadProcessFailed};
    auto arguments = trusted_git_observer_process_arguments();
    arguments.insert(arguments.end(), {"ls-remote", "--exit-code", "--", *package.package_base().source().location().value(), "HEAD"});
    ExplicitProcessInvocation invocation{"/usr/bin/git", std::move(arguments),
                                         trusted_git_process_environment(TrustedGitProcessEnvironmentMode::ReadOnlyObservation)};
    invocation.working_directory_fd = directory.value;
    invocation.standard_input_fd = input.value;
    const BoundedProcessPolicy policy{std::chrono::seconds(30), std::chrono::seconds(1), MAX_RECIPE_HEAD_OUTPUT, true};
    const auto observed = [&] {
#ifdef MOGUET_ENABLE_DEVEL_TRACKING_BOOTSTRAP_TEST_HOOKS
        if(g_bootstrap_hooks.recipe_head) return g_bootstrap_hooks.recipe_head(invocation, policy);
#endif
        return capture_bounded_explicit_process_output_raw(invocation, policy);
    }();
    const auto head = parse_recipe_head(observed);
    if(const auto* unavailable = std::get_if<DevelTrackingBootstrapUnavailable>(&head)) return *unavailable;
    const auto& revision = std::get<SourceRevisionIdentity>(head);

    // cgit's immutable id selects the same recipe commit advertised by Git.
    // The bytes remain untrusted trial metadata, never reviewed/source proof.
    static CurlGlobal curl_global;
    std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl(curl_easy_init(), curl_easy_cleanup);
    if(!curl) return DevelTrackingBootstrapUnavailable{Reason::RecipeMetadataUnavailable};
    std::unique_ptr<char, decltype(&curl_free)> escaped(
        curl_easy_escape(curl.get(), package.package_base().package_base().c_str(), 0), curl_free);
    if(!escaped) return DevelTrackingBootstrapUnavailable{Reason::RecipeMetadataUnavailable};
    const std::string url = "https://aur.archlinux.org/cgit/aur.git/plain/.SRCINFO?h=" +
                            std::string(escaped.get()) + "&id=" + *revision.git_commit();
#ifdef MOGUET_ENABLE_DEVEL_TRACKING_BOOTSTRAP_TEST_HOOKS
    if(g_bootstrap_hooks.recipe_metadata) {
        auto metadata = g_bootstrap_hooks.recipe_metadata(url);
        if(!metadata || metadata->size() > MAX_RECIPE_METADATA)
            return DevelTrackingBootstrapUnavailable{Reason::RecipeMetadataUnavailable};
        return RecipeObservation{revision, std::move(*metadata)};
    }
#endif
    std::string metadata;
    if(curl_easy_setopt(curl.get(), CURLOPT_URL, url.c_str()) != CURLE_OK ||
       curl_easy_setopt(curl.get(), CURLOPT_PROTOCOLS_STR, "https") != CURLE_OK ||
       curl_easy_setopt(curl.get(), CURLOPT_FOLLOWLOCATION, 0L) != CURLE_OK ||
       curl_easy_setopt(curl.get(), CURLOPT_TIMEOUT, 30L) != CURLE_OK ||
       curl_easy_setopt(curl.get(), CURLOPT_CONNECTTIMEOUT, 10L) != CURLE_OK ||
       curl_easy_setopt(curl.get(), CURLOPT_WRITEFUNCTION, receive_metadata) != CURLE_OK ||
       curl_easy_setopt(curl.get(), CURLOPT_WRITEDATA, &metadata) != CURLE_OK ||
       curl_easy_perform(curl.get()) != CURLE_OK) return DevelTrackingBootstrapUnavailable{Reason::RecipeMetadataUnavailable};
    long status = 0;
    if(curl_easy_getinfo(curl.get(), CURLINFO_RESPONSE_CODE, &status) != CURLE_OK || status != 200)
        return DevelTrackingBootstrapUnavailable{Reason::RecipeMetadataUnavailable};
    return RecipeObservation{revision, std::move(metadata)};
}

std::optional<InstalledPackageStateSnapshot> complete_installed_group(const PackageChildIdentity& package) {
    const auto context = observe_aur_devel_update_context();
    if(!context.installed_inventory) return {};
    const auto* inventory = std::get_if<InstalledPackageStateSnapshot>(&*context.installed_inventory);
    if(!inventory) return {};
    InstalledPackageStateSnapshot group;
    for(const auto& [name, installed] : *inventory) {
        if(!installed.package_base.value()) return {};
        if(*installed.package_base.value() == package.package_base().package_base()) {
            if(installed.reason == InstalledPackageReason::Unknown) return {};
            group.emplace(name, installed);
        }
    }
    if(!group.contains(package.package_name())) return {};
    return group;
}

bool valid_reviewed(const ReviewedSourceStateStoreRead& read) {
    return (std::holds_alternative<ReviewedSourceStateMissing>(read.observation) && !read.observed) ||
           (std::holds_alternative<ReviewedSourceStateLoaded>(read.observation) && read.observed);
}
} // namespace

DevelTrackingBootstrapTrial::DevelTrackingBootstrapTrial(
    PackageChildIdentity package, SourceRevisionIdentity revision, std::string metadata,
    std::vector<DevelTrackingBootstrapChild> selected, InstalledPackageStateSnapshot installed_group,
    std::vector<std::string> declared, ReviewedSourceStateStoreRead reviewed)
    : selected_children_(std::move(selected)), installed_group_(std::move(installed_group)), declared_children_(std::move(declared)),
      package_(std::move(package)), recipe_revision_(std::move(revision)), source_metadata_(std::move(metadata)),
      reviewed_(std::move(reviewed)) {
}

namespace {
// Declaration shape only: tracked regular bytes and their use remain owned by
// full review, the exact S3 snapshot and S4's evaluated input correlation.
bool supported_bootstrap_source_basename(const std::string& name) {
    return !name.empty() && name.size() <= 255 && name.front() != '.' &&
           name.find("..") == std::string::npos && name != "PKGBUILD" &&
           std::all_of(name.begin(), name.end(), [](unsigned char character) {
               return (character >= 'a' && character <= 'z') ||
                      (character >= 'A' && character <= 'Z') ||
                      (character >= '0' && character <= '9') ||
                      character == '_' || character == '-' || character == '+' || character == '.';
           });
}

std::optional<Reason> bootstrap_source_unavailable_reason(const PackageChildIdentity& package, const std::string& srcinfo) {
    const auto sources = parse_srcinfo_source_metadata(srcinfo);
    const auto metadata = parse_local_package_metadata(srcinfo);
    if(!sources.is_success() || !metadata.is_success()) return Reason::RecipeMetadataMalformed;
    if(sources.metadata()->package_base != package.package_base().package_base() ||
       metadata.metadata()->package_base != package.package_base().package_base() ||
       std::none_of(metadata.metadata()->children.begin(), metadata.metadata()->children.end(),
                    [&](const auto& child) { return child.name == package.package_name(); })) return Reason::UnsupportedSource;
    // Match S4's bounded input count without treating trial metadata as proof.
    constexpr std::size_t MAX_BOOTSTRAP_SOURCE_ENTRIES = 64;
    if(sources.metadata()->source_entries.empty() ||
       sources.metadata()->source_entries.size() > MAX_BOOTSTRAP_SOURCE_ENTRIES) return Reason::UnsupportedSourceCount;
    std::set<std::string> destinations;
    bool has_tracking_git = false;
    for(const auto& entry : sources.metadata()->source_entries) {
        const auto& source = entry.parsed_source;
        if(entry.architecture_qualifier) return Reason::UnsupportedSource;
        if(source.kind == ParsedSourceEntryKind::Local) {
            // No aliases or nested paths: makepkg resolves those by destination
            // basename, which is not an exact reviewed recipe path correlation.
            // Excluding dot-prefixed inputs also excludes .SRCINFO, Git metadata
            // and the private .moguet-* authority/working names.
            if(source.destination_name || !supported_bootstrap_source_basename(source.source_payload)) return Reason::UnsupportedLocalSource;
            if(!destinations.insert(source.source_payload).second) return Reason::SourceDestinationCollision;
            continue;
        }
        if(source.kind != ParsedSourceEntryKind::Vcs || !source.vcs ||
           source.vcs->recognized_kind != ParsedSourceVcsKind::Git ||
           source.vcs->declaration_kind != ParsedSourceVcsDeclarationKind::ExplicitPrefix ||
           source.transport_scheme != std::optional<std::string>("https") || source.vcs->query) return Reason::UnsupportedSource;
        if(has_tracking_git) return Reason::MultipleTrackingSources;
        if(source.vcs->selector) {
            const auto& selector = *source.vcs->selector;
            if(source.vcs->component_order != ParsedSourceVcsComponentOrder::FragmentOnly ||
               selector.recognized_role != ParsedSourceSelectorRole::Branch || selector.key != "branch" ||
               !std::holds_alternative<ValidatedExactGitBranch>(validate_observed_git_branch(selector.value))) return Reason::UnsupportedSource;
        } else if(source.vcs->component_order != ParsedSourceVcsComponentOrder::None)
            return Reason::UnsupportedSource;
        try {
            static_cast<void>(ValidatedHttpsGitRemote::make(source.source_location));
        } catch(const std::invalid_argument&) {
            return Reason::UnsupportedSource;
        }
        std::string destination;
        if(source.destination_name) {
            destination = *source.destination_name;
        } else {
            // makepkg get_filename(git): use the parsed, selector-free URL leaf
            // after one trailing slash, then remove the first .git and its suffix.
            destination = source.source_location;
            if(destination.ends_with('/')) destination.pop_back();
            destination.erase(0, destination.find_last_of('/') + 1);
            if(const auto suffix = destination.find(".git"); suffix != std::string::npos) destination.erase(suffix);
        }
        if(!supported_bootstrap_source_basename(destination)) return Reason::UnsupportedSource;
        if(!destinations.insert(destination).second) return Reason::SourceDestinationCollision;
        has_tracking_git = true;
    }
    if(!has_tracking_git) return Reason::UnsupportedSource;
    return std::nullopt;
}
} // namespace

DevelTrackingBootstrapObservation observe_devel_tracking_bootstrap(const PackageChildIdentity& package) {
    return observe_devel_tracking_bootstrap(std::vector<PackageChildIdentity>{package});
}
DevelTrackingBootstrapObservation observe_devel_tracking_bootstrap(const std::vector<PackageChildIdentity>& packages) {
    try {
        if(packages.empty()) return DevelTrackingBootstrapUnavailable{Reason::InstalledStateUnavailable};
        const auto& package = packages.front();
        const auto& base = package.package_base();
        if(!is_valid_package_name(base.package_base()) ||
           base.source() != PackageSourceIdentity::aur(SourceLocationIdentity::known_git_remote(
                                "https://aur.archlinux.org/" + base.package_base() + ".git")))
            return DevelTrackingBootstrapUnavailable{Reason::RecipeUnavailable};
        const auto group = complete_installed_group(package);
        if(!group) return DevelTrackingBootstrapUnavailable{Reason::InstalledStateUnavailable};
        std::set<std::string> selected_names;
        std::vector<DevelTrackingBootstrapChild> selected;
        std::optional<ReviewedSourceStateStoreRead> reviewed;
        for(const auto& child : packages) {
            if(child.package_base() != base || !selected_names.insert(child.package_name()).second ||
               !group->contains(child.package_name())) return DevelTrackingBootstrapUnavailable{Reason::InstalledStateUnavailable};
            const auto local = observe_devel_bootstrap_local_state(child);
            if(!local.provenance || !std::holds_alternative<DevelBuildProvenanceStoreMissing>(*local.provenance))
                return DevelTrackingBootstrapUnavailable{Reason::ProvenanceNotMissing};
            const auto* installed = local.installed ? std::get_if<CurrentInstalledArtifactBindingObserved>(&*local.installed) : nullptr;
            if(!installed) return DevelTrackingBootstrapUnavailable{Reason::InstalledStateUnavailable};
            const auto* current_reviewed = local.reviewed ? std::get_if<ReviewedSourceStateStoreRead>(&*local.reviewed) : nullptr;
            if(!current_reviewed || !valid_reviewed(*current_reviewed) || (reviewed && *reviewed != *current_reviewed))
                return DevelTrackingBootstrapUnavailable{Reason::ReviewedStateInvalid};
            reviewed = *current_reviewed;
            selected.push_back({child, installed->binding(), *installed->binding().version().full_version()});
        }
        const auto observed_recipe = observe_recipe(package);
        if(const auto* unavailable = std::get_if<DevelTrackingBootstrapUnavailable>(&observed_recipe)) return *unavailable;
        const auto& recipe = std::get<RecipeObservation>(observed_recipe);
        if(const auto reason = bootstrap_source_unavailable_reason(package, recipe.srcinfo)) return DevelTrackingBootstrapUnavailable{*reason};
        const auto metadata = parse_local_package_metadata(recipe.srcinfo);
        std::vector<std::string> declared;
        for(const auto& child : metadata.metadata()->children)
            declared.push_back(child.name);
        // Never silently discard stale installed children from I_db to form I.
        for(const auto& [name, installed] : *group) {
            static_cast<void>(installed);
            if(std::find(declared.begin(), declared.end(), name) == declared.end())
                return DevelTrackingBootstrapUnavailable{Reason::UndeclaredInstalledChild};
        }
        for(const auto& child : selected) {
            const auto after = observe_devel_bootstrap_local_state(child.package);
            const auto* installed = after.installed ? std::get_if<CurrentInstalledArtifactBindingObserved>(&*after.installed) : nullptr;
            const auto* current_reviewed = after.reviewed ? std::get_if<ReviewedSourceStateStoreRead>(&*after.reviewed) : nullptr;
            if(!after.provenance || !std::holds_alternative<DevelBuildProvenanceStoreMissing>(*after.provenance) ||
               !installed || installed->binding() != child.installed || !current_reviewed || *current_reviewed != *reviewed)
                return DevelTrackingBootstrapUnavailable{Reason::ObservationChanged};
        }
        if(complete_installed_group(package) != group) return DevelTrackingBootstrapUnavailable{Reason::ObservationChanged};
        return std::shared_ptr<const DevelTrackingBootstrapTrial>(new DevelTrackingBootstrapTrial(
            package, recipe.revision, recipe.srcinfo, std::move(selected), *group, std::move(declared), *reviewed));
    } catch(const GitObservationCancelled&) {
        throw;
    } catch(const std::bad_alloc&) {
        throw;
    } catch(const std::exception&) {
        return DevelTrackingBootstrapUnavailable{Reason::ObservationChanged};
    }
}

bool revalidate_devel_tracking_bootstrap(const DevelTrackingBootstrapTrial& trial) {
    std::vector<PackageChildIdentity> packages;
    for(const auto& child : trial.selected_children())
        packages.push_back(child.package);
    const auto fresh = observe_devel_tracking_bootstrap(packages);
    const auto* observed = std::get_if<std::shared_ptr<const DevelTrackingBootstrapTrial>>(&fresh);
    return observed && (*observed)->recipe_revision() == trial.recipe_revision() &&
           (*observed)->source_metadata() == trial.source_metadata() &&
           (*observed)->selected_children() == trial.selected_children() &&
           (*observed)->installed_group() == trial.installed_group() && (*observed)->reviewed() == trial.reviewed();
}

#ifdef MOGUET_ENABLE_DEVEL_TRACKING_BOOTSTRAP_TEST_HOOKS
void set_devel_tracking_bootstrap_test_hooks(DevelTrackingBootstrapTestHooks hooks) {
    g_bootstrap_hooks = std::move(hooks);
}
#endif

bool is_initial_devel_bootstrap_observation(const AurUpdatePlanEntry& entry, const DevelPackageAssessment& evidence) noexcept {
    return entry.devel_assessment_origin == AurDevelAssessmentOrigin::CurrentObservation &&
           entry.devel_assessment == evidence.assessment && evidence.stage == DevelPackageAssessmentStage::Provenance &&
           !evidence.issue && evidence.before.provenance &&
           std::holds_alternative<DevelBuildProvenanceStoreMissing>(*evidence.before.provenance) &&
           !evidence.before.installed && !evidence.before.reviewed && !evidence.after.provenance &&
           !evidence.after.installed && !evidence.after.reviewed && !evidence.remote &&
           evidence.post_check == DevelPackagePostCheck::NotAttempted &&
           project_aur_update_effective_state(entry) == AurUpdateEffectiveState::RequiresCheck &&
           *entry.devel_assessment.requires_check_reason() == DevelRequiresCheckReason::ProvenanceMissing &&
           entry.aur_package && entry.installed_name == entry.aur_package->aur_name;
}
