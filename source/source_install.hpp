#pragma once

#include "app_config.hpp"
#include "artifact_install_plan.hpp"
#include "aur_upgrade_patch.hpp"
#include "dependency_provider.hpp"
#include "dependency_cleanup_execution.hpp"
#include "dependency_plan.hpp"
#include "package_metadata.hpp"
#include "repository_query.hpp"
#include "separated_package_base_source_build.hpp"
#include "source_build.hpp"
#include "source_preference.hpp"
#include "trusted_alpm_receipt_transport.hpp"
#include "trusted_cache.hpp"

#include <algorithm>
#include <exception>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>

struct AppConfig;
class LocalBuildPlan;
class LocalSourceBuildDependencyPreparation;
class RemoteAurCleanupCandidateCollector;
struct PreparedProductionSourceBuildInvocation;

PreparedProductionSourceBuildInvocation
prepare_local_source_build_dependency_invocation(
    LocalSourceBuildDependencyPreparation preparation,
    const ValidatedCacheRoot& cache_root,
    const AppConfig& config);

// Empty remote invocationをgeneric callerが捏造して通さないためのauthority。
// local rootを別ownerが保持するpreparationだけが生成できる。
class LocalSourceBuildInvocationAuthority final {
    LocalSourceBuildInvocationAuthority() noexcept = default;

    friend PreparedProductionSourceBuildInvocation
    prepare_local_source_build_dependency_invocation(
        LocalSourceBuildDependencyPreparation preparation,
        const ValidatedCacheRoot& cache_root,
        const AppConfig& config);

public:
    LocalSourceBuildInvocationAuthority(
        const LocalSourceBuildInvocationAuthority&) = default;
    LocalSourceBuildInvocationAuthority(
        LocalSourceBuildInvocationAuthority&&) noexcept = default;
    LocalSourceBuildInvocationAuthority& operator=(
        const LocalSourceBuildInvocationAuthority&) = default;
    LocalSourceBuildInvocationAuthority& operator=(
        LocalSourceBuildInvocationAuthority&&) noexcept = default;
    ~LocalSourceBuildInvocationAuthority() = default;
};

enum class SourceBuildSourceKind {
    Repository,
    Aur,
};

// PackageBaseだけを入力にcanonical key / official checkout URLを構成し、
// URL leafからPackageBaseを逆算させないclosed source identity。
class SourceCheckoutIdentity final {
public:
    [[nodiscard]] const std::string& package_base() const noexcept {
        return package_base_;
    }
    [[nodiscard]] const std::string& canonical_source_key() const noexcept {
        return canonical_source_key_;
    }
    [[nodiscard]] const std::string& git_url() const noexcept {
        return git_url_;
    }

    bool operator==(const SourceCheckoutIdentity&) const = default;

private:
    SourceCheckoutIdentity(
        SourceBuildSourceKind source_kind,
        std::string package_base)
        : package_base_(std::move(package_base)) {
        switch(source_kind) {
            case SourceBuildSourceKind::Repository:
                canonical_source_key_ = "repository:" + package_base_;
                git_url_ =
                    "https://gitlab.archlinux.org/archlinux/packaging/packages/" +
                    package_base_ + ".git";
                break;
            case SourceBuildSourceKind::Aur:
                canonical_source_key_ = "aur:" + package_base_;
                git_url_ = "https://aur.archlinux.org/" + package_base_ + ".git";
                break;
        }
    }

    std::string package_base_;
    std::string canonical_source_key_;
    std::string git_url_;

    friend class ResolvedRepositorySourceBuildIdentity;
    friend class ResolvedAurSourceBuildIdentity;
};

// strict repository exact observationと、それだけから導いたcheckout identityを
// 同じowned valueへ閉じ込める。requested childとPackageBaseは別fieldで保持する。
class ResolvedRepositorySourceBuildIdentity final {
public:
    explicit ResolvedRepositorySourceBuildIdentity(
        RepositoryPackagePresent exact_package)
        : exact_package_(std::move(exact_package)),
          checkout_(
              SourceBuildSourceKind::Repository,
              exact_package_.package_base) {
        if(exact_package_.repository_name.empty()) {
            throw std::invalid_argument(
                "Repository source-build identity has no repository name.");
        }
        if(exact_package_.configured_repository_order.has_value()) {
            const auto& order =
                exact_package_.configured_repository_order.value();
            if(exact_package_.configured_order >= order.size() ||
               order[exact_package_.configured_order] !=
                   exact_package_.repository_name) {
                throw std::invalid_argument(
                    "Repository source-build identity has inconsistent repository provenance.");
            }
        }
    }

    [[nodiscard]] const RepositoryPackagePresent& exact_package()
        const noexcept {
        return exact_package_;
    }
    [[nodiscard]] const std::string& requested_child() const noexcept {
        return exact_package_.package_name;
    }
    [[nodiscard]] const std::string& package_base() const noexcept {
        return exact_package_.package_base;
    }
    [[nodiscard]] const SourceCheckoutIdentity& checkout() const noexcept {
        return checkout_;
    }

    bool operator==(const ResolvedRepositorySourceBuildIdentity&) const =
        default;

private:
    RepositoryPackagePresent exact_package_;
    SourceCheckoutIdentity checkout_;
};

class ResolvedAurSourceBuildIdentity final {
public:
    ResolvedAurSourceBuildIdentity(
        std::string requested_name,
        std::string package_base)
        : requested_name_(std::move(requested_name)),
          checkout_(SourceBuildSourceKind::Aur, std::move(package_base)) {
    }

    [[nodiscard]] const std::string& requested_name() const noexcept {
        return requested_name_;
    }
    [[nodiscard]] const SourceCheckoutIdentity& checkout() const noexcept {
        return checkout_;
    }
    [[nodiscard]] bool has_distinct_package_base() const noexcept {
        return requested_name_ != checkout_.package_base();
    }

    bool operator==(const ResolvedAurSourceBuildIdentity&) const = default;

private:
    std::string requested_name_;
    SourceCheckoutIdentity checkout_;
};

// Resolver result自体もsource-specific alternativeへ閉じ、source kindと
// unrelated stringsをcallerが別々に組み立てる余地を持たせない。
class ResolvedSourceBuildIdentity final {
public:
    explicit ResolvedSourceBuildIdentity(
        ResolvedRepositorySourceBuildIdentity repository)
        : source_(std::move(repository)) {
    }
    explicit ResolvedSourceBuildIdentity(
        ResolvedAurSourceBuildIdentity aur)
        : source_(std::move(aur)) {
    }

    [[nodiscard]] SourceBuildSourceKind source_kind() const noexcept {
        return std::holds_alternative<ResolvedRepositorySourceBuildIdentity>(
                   source_)
                   ? SourceBuildSourceKind::Repository
                   : SourceBuildSourceKind::Aur;
    }
    [[nodiscard]] const std::string& requested_name() const noexcept {
        if(const auto* repository = repository_identity();
           repository != nullptr) {
            return repository->requested_child();
        }
        return std::get<ResolvedAurSourceBuildIdentity>(source_)
            .requested_name();
    }
    [[nodiscard]] const SourceCheckoutIdentity& checkout() const noexcept {
        if(const auto* repository = repository_identity();
           repository != nullptr) {
            return repository->checkout();
        }
        return std::get<ResolvedAurSourceBuildIdentity>(source_).checkout();
    }
    [[nodiscard]] const std::string& package_base() const noexcept {
        return checkout().package_base();
    }
    [[nodiscard]] const std::string& canonical_source_key() const noexcept {
        return checkout().canonical_source_key();
    }
    [[nodiscard]] const std::string& git_url() const noexcept {
        return checkout().git_url();
    }
    [[nodiscard]] bool has_distinct_package_base() const noexcept {
        if(const auto* aur =
               std::get_if<ResolvedAurSourceBuildIdentity>(&source_);
           aur != nullptr) {
            return aur->has_distinct_package_base();
        }
        return requested_name() != package_base();
    }
    [[nodiscard]] const ResolvedRepositorySourceBuildIdentity*
    repository_identity() const noexcept {
        return std::get_if<ResolvedRepositorySourceBuildIdentity>(&source_);
    }

    const ResolvedAurSourceBuildIdentity* aur_identity() const noexcept {
        return std::get_if<ResolvedAurSourceBuildIdentity>(&source_);
    }

    bool operator==(const ResolvedSourceBuildIdentity&) const = default;

private:
    std::variant<
        ResolvedRepositorySourceBuildIdentity,
        ResolvedAurSourceBuildIdentity>
        source_;
};

enum class RequiredTargetProvenance {
    Unspecified,
    RepositoryExactPackageProjection,
    AurBuildPlanProjection,
};

enum class ArtifactLifecycleIntent {
    Unspecified,
    SingularCompatibility,
    PackageBaseSet,
};

// production all-target preflightで確定し、mutation phaseまで保持する1 build unit。
// Artifact path/identity/install directiveはPR4 lifecycle内部でだけ生成する。
struct ProductionSourceBuildWorkItem {
    SourceBuildRequest request;
    // POLICY(#268): PackageBase execution unitのinstall対象とreasonはこのvectorが正本。
    // singular executor用request.package_nameはsize 1の場合だけ設定する。
    std::vector<RequiredPackageArtifactTarget> required_targets;
    // 利用者が選択したofficial providerを、対応するAUR build unitの
    // execution前dependency transactionまでtyped identityのまま保持する。
    std::vector<ProvidedDependency> selected_repository_providers;
    // AUR BuildPlan projectionだけが、artifact targetとselected repository
    // providerをexact edge indexへ束縛する。別routeはemptyのままであり、
    // 後段がpackage nameからedgeを再推定してはならない。
    std::vector<std::size_t> build_plan_dependency_edge_indices;
    std::vector<std::size_t> selected_repository_provider_edge_indices;
    // required targetのauthorityとartifact execution selectorを別domainで保持する。
    RequiredTargetProvenance required_target_provenance =
        RequiredTargetProvenance::Unspecified;
    ArtifactLifecycleIntent artifact_lifecycle_intent =
        ArtifactLifecycleIntent::Unspecified;
    // repository projectionだけがstrict exact observationを保持する。
    std::optional<ResolvedRepositorySourceBuildIdentity>
        repository_identity = std::nullopt;
    bool uses_system_update_baseline = false;
    // dependency/provider resolutionが問い合わせたconfiguration snapshot。
    // nulloptはrepository authority未問い合わせを表す。
    std::optional<std::vector<std::string>> configured_repository_order =
        std::nullopt;
    // 1 invocationでadoptした同一cache-root capabilityを全build unitが共有する。
    // static model生成中はemptyで、production invocation preparationだけが設定する。
    std::optional<ValidatedCacheRoot> cache_root;
    bool operator==(const ProductionSourceBuildWorkItem&) const = default;
};

// The prepared order belongs to this invocation. Retain the grant even if a
// mutable execution request loses its identity, slot, or entire work item.
class PreparedSourceReviewPolicy final {
public:
    PreparedSourceReviewPolicy() = default;
    bool operator==(const PreparedSourceReviewPolicy&) const = default;

private:
    friend struct PreparedProductionSourceBuildInvocation;
    friend PreparedProductionSourceBuildInvocation prepare_production_source_build_invocation(
        std::vector<ProductionSourceBuildWorkItem>, const AppConfig&);
    friend PreparedProductionSourceBuildInvocation prepare_local_source_build_dependency_invocation(
        LocalSourceBuildDependencyPreparation, const ValidatedCacheRoot&, const AppConfig&);
    explicit PreparedSourceReviewPolicy(const AppConfig& config, const std::vector<ProductionSourceBuildWorkItem>& items)
        : owner_(config.review_policy_invocation()) {
        if(!config.reviewed_source_policy()) return;
        this->grants_.reserve(items.size());
        for(const auto& item : items) {
            this->grants_.push_back({item.request.review_policy_work_item, item.required_target_provenance, item.artifact_lifecycle_intent,
                                     item.repository_identity, item.repository_identity ? std::optional(item.request) : std::nullopt,
                                     item.repository_identity ? item.required_targets : std::vector<RequiredPackageArtifactTarget>{}});
        }
    }
    std::shared_ptr<const ReviewedSourcePolicyInvocation> owner_;
    struct WorkItem {
        std::shared_ptr<const ReviewedSourcePolicyWorkItem> grant;
        RequiredTargetProvenance provenance;
        ArtifactLifecycleIntent lifecycle;
        std::optional<ResolvedRepositorySourceBuildIdentity> repository_identity;
        std::optional<SourceBuildRequest> repository_request;
        std::vector<RequiredPackageArtifactTarget> repository_targets;
        bool operator==(const WorkItem&) const = default;
    };
    std::vector<WorkItem> grants_;
};

// PacmanDatabasePathsはinvocationで1回だけ解決し、全build unitで共有する。
struct PreparedProductionSourceBuildInvocation {
    std::vector<ProductionSourceBuildWorkItem> work_items;
    std::vector<ProvidedDependency> selected_repository_providers;
    PacmanDatabasePaths database_paths;
    std::optional<ValidatedCacheRoot> cache_root;
    std::optional<LocalSourceBuildInvocationAuthority>
        local_source_authority = std::nullopt;
    PreparedSourceReviewPolicy review_policy{};
    // Check the captured invocation and every selected grant before any cache or
    // repository phase, including mixed installs whose binary phase runs first.
    void require_matching_review_policy(const AppConfig& config) const;
    void require_matching_patches() const {
        for(const auto& item : this->work_items) {
            if(item.request.upgrade_patch) item.request.upgrade_patch->require_matches(item);
        }
    }
};

class ReviewedSourcePolicyInvocation;
class ReviewedSourceProductionReview;

// Only the two remote preparation owners can attach this grant. It is tied
// to the very same single-use preflight slot that supplies the CAS observation.
class ReviewedSourcePolicyWorkItem final {
    friend PreparedProductionSourceBuildInvocation prepare_production_source_build_invocation(
        std::vector<ProductionSourceBuildWorkItem>, const AppConfig&);
    friend class AurUpgradePatchSet;
    friend class ReviewedSourceProductionReview;
    friend struct PreparedProductionSourceBuildInvocation;

    ReviewedSourcePolicyWorkItem(const ReviewedSourcePolicyWorkItem&) = delete;
    ReviewedSourcePolicyWorkItem(std::shared_ptr<const ReviewedSourcePolicyInvocation> invocation,
                                 const SourceBuildRequest& request, std::vector<RequiredPackageArtifactTarget> children, bool rm_deps)
        : invocation_(std::move(invocation)), prepared_(request), children_(std::move(children)), rm_deps_(rm_deps) {
    }

    [[nodiscard]] bool matches(const SourceBuildRequest&, const std::vector<RequiredPackageArtifactTarget>&, const AppConfig&) const;
    std::shared_ptr<const ReviewedSourcePolicyInvocation> invocation_;
    SourceBuildRequest prepared_;
    std::vector<RequiredPackageArtifactTarget> children_;
    bool rm_deps_;
};

inline bool ReviewedSourcePolicyWorkItem::matches(const SourceBuildRequest& request, const std::vector<RequiredPackageArtifactTarget>& targets, const AppConfig& config) const {
    const auto& prepared = this->prepared_;
    if(!config.reviewed_source_policy() || config.reviewed_source_policy() != this->invocation_ ||
       !prepared.reviewed_state_preflight || request.reviewed_state_preflight != prepared.reviewed_state_preflight ||
       request.package_name != prepared.package_name || request.checkout_name != prepared.checkout_name ||
       request.aur_review_identity != prepared.aur_review_identity || request.git_url != prepared.git_url ||
       request.needed != prepared.needed || request.ordinary_devel_package_base != prepared.ordinary_devel_package_base ||
       request.suppress_review_recipe_edit_capture != prepared.suppress_review_recipe_edit_capture || request.upgrade_patch != prepared.upgrade_patch || config.rm_deps != this->rm_deps_ ||
       (prepared.authoritative_devel_update && !request.authoritative_devel_update) ||
       (prepared.devel_tracking_bootstrap && request.devel_tracking_bootstrap != prepared.devel_tracking_bootstrap) ||
       (request.only_if_updated && !prepared.only_if_updated)) return false;
    return std::equal(this->children_.begin(), this->children_.end(), targets.begin(), targets.end(),
                      [&](const auto& child, const auto& executing) {
                          // Registered Version updates may gain a version guard after the system phase.
                          const auto& version = executing.automatic_version_update;
                          const bool refined = prepared.only_if_updated && !request.only_if_updated && !child.automatic_version_update &&
                                               version && version->package_base == child.package_base && version->package_name == child.package_name;
                          return child.package_base == executing.package_base && child.package_name == executing.package_name &&
                                 child.desired_reason == executing.desired_reason && child.expected_full_version == executing.expected_full_version &&
                                 (child.automatic_version_update == version || refined);
                      });
}

inline void PreparedProductionSourceBuildInvocation::require_matching_review_policy(const AppConfig& config) const {
    if(config.review_policy_invocation() != this->review_policy.owner_ ||
       (this->local_source_authority && config.reviewed_source_policy())) {
        throw std::logic_error("Prepared source work belongs to a different review policy invocation.");
    }
    if(!config.reviewed_source_policy()) {
        if(std::any_of(this->work_items.begin(), this->work_items.end(), [](const auto& item) { return item.request.review_policy_work_item != nullptr; }))
            throw std::logic_error("Prepared source work contains an unexpected recipe policy grant.");
        return;
    }
    if(this->review_policy.grants_.size() != this->work_items.size())
        throw std::logic_error("Prepared source work no longer matches its reviewed recipe route.");
    for(std::size_t index = 0; index < this->work_items.size(); ++index) {
        const auto& item = this->work_items[index];
        const auto& request = item.request;
        const auto& binding = this->review_policy.grants_[index];
        const auto& grant = binding.grant;
        if(binding.provenance != item.required_target_provenance || binding.lifecycle != item.artifact_lifecycle_intent ||
           grant != request.review_policy_work_item || static_cast<bool>(grant) != request.aur_review_identity.has_value())
            throw std::logic_error("Prepared source work no longer matches its reviewed recipe route.");
        if(binding.repository_identity != item.repository_identity ||
           (binding.repository_request && (*binding.repository_request != request || binding.repository_targets != item.required_targets)))
            throw std::logic_error("Prepared repository source identity changed after preparation.");
        if(grant && !config.has_interactive_recipe_review())
            throw std::logic_error("Prepared recipe policy work requires interactive review.");
        if(grant && (grant->prepared_.only_if_updated != request.only_if_updated ||
                     grant->prepared_.authoritative_devel_update != request.authoritative_devel_update ||
                     grant->prepared_.devel_tracking_bootstrap != request.devel_tracking_bootstrap ||
                     !grant->matches(request, item.required_targets, config))) {
            throw std::logic_error("Prepared source work no longer matches its reviewed recipe route.");
        }
    }
}

enum class ReviewedSourceFatalStateObservationStatus {
    Inapplicable,
    Completed,
};

// Value-only request snapshot. The single-consumption reviewed-state slot is
// deliberately replaced with its completed/inapplicable observation status.
struct SourceBuildRequestObservation {
    std::string package_name;
    std::string checkout_name;
    std::string git_url;
    SourceBuildEnvironment custom_environment;
    SourceEnvironmentEmptyValuePolicy empty_value_policy =
        SourceEnvironmentEmptyValuePolicy::Omit;
    std::optional<SourceUpdateBaseline> update_baseline;
    std::optional<SourceInstalledSnapshot> installed_snapshot;
    bool only_if_updated = false;
    bool needed = false;
    std::optional<PackageBaseIdentity> aur_review_identity;
    ReviewedSourceFatalStateObservationStatus reviewed_state =
        ReviewedSourceFatalStateObservationStatus::Inapplicable;
    std::shared_ptr<const DevelTrackingBootstrapTrial> devel_tracking_bootstrap = nullptr;
    bool ordinary_devel_package_base = false;
};

// Value-only work-item projection. It intentionally has neither cache_root nor
// a ReviewedSourceFatalStatePreflightSlot and cannot be passed to an executor.
struct ProductionSourceBuildWorkItemObservation {
    SourceBuildRequestObservation request;
    std::vector<RequiredPackageArtifactTarget> required_targets;
    std::vector<ProvidedDependency> selected_repository_providers;
    std::vector<std::size_t> build_plan_dependency_edge_indices;
    std::vector<std::size_t>
        selected_repository_provider_edge_indices;
    RequiredTargetProvenance required_target_provenance =
        RequiredTargetProvenance::Unspecified;
    ArtifactLifecycleIntent artifact_lifecycle_intent =
        ArtifactLifecycleIntent::Unspecified;
    std::optional<ResolvedRepositorySourceBuildIdentity>
        repository_identity;
    bool uses_system_update_baseline = false;
    std::optional<std::vector<std::string>>
        configured_repository_order;
};

// Read-only production preflight snapshot. Unlike
// PreparedProductionSourceBuildInvocation, this type is not accepted by any
// executor and never retains a cache capability.
struct ProductionSourceBuildPreparationObservation {
    std::vector<ProductionSourceBuildWorkItemObservation> work_items;
    std::vector<ProvidedDependency> selected_repository_providers;
    PacmanDatabasePaths database_paths;
};

enum class ProductionSourceBuildWorkItemStatus {
    NotAttempted,
    Succeeded,
    // Normal returned result; whole authoritative product is in devel_execution.
    AuthoritativePartial,
    Failed,
};

enum class ProductionSourceBuildFailureStage {
    Review,
    Build,
    ArtifactValidation,
    InstallPreparation,
    InstallTransaction,
    Cleanup,
    Other,
};

// Invocation entry exists before execution. Reached work advances the shared
// staged outcome; failure_exception retains the original typed error rather
// than reducing PackageMetadataError or transaction evidence to prose.
struct ProductionSourceBuildWorkItemOutcome {
    std::string package_base;
    ProductionSourceBuildWorkItemStatus status =
        ProductionSourceBuildWorkItemStatus::NotAttempted;
    std::optional<ProductionSourceBuildStagedOutcome>
        production_outcome;
    std::optional<ProductionSourceBuildFailureStage> failure_stage;
    std::optional<std::string> diagnostic;
    std::exception_ptr failure_exception;
    std::shared_ptr<const AurUpdateQueryResult> devel_update_query = nullptr;
    std::optional<ReviewedDevelExecutionSnapshot> devel_execution = std::nullopt;
};

struct ProductionSourceBuildInvocationResult {
    std::vector<ProductionSourceBuildWorkItemOutcome> work_items;

    bool is_success() const noexcept;
    // Partial is a normal result, but never complete command success.
    int command_exit_status() const noexcept;
};

// Normal source-build CLI preserves the complete preinitialized aggregate on
// failure while keeping the exact typed cause available for inspection.
class ProductionSourceBuildInvocationError final
    : public std::runtime_error {
    ProductionSourceBuildInvocationResult result_;
    std::size_t failed_work_item_index_ = 0;

public:
    ProductionSourceBuildInvocationError(
        ProductionSourceBuildInvocationResult result,
        std::size_t failed_work_item_index,
        const std::string& diagnostic);

    const ProductionSourceBuildInvocationResult& result() const noexcept {
        return result_;
    }

    std::size_t failed_work_item_index() const noexcept {
        return failed_work_item_index_;
    }

    ProductionSourceBuildFailureStage failure_stage() const;
    void rethrow_failure() const;
};

std::string format_production_source_build_invocation_failure(
    const ProductionSourceBuildInvocationError& error);

// Remote buildのroute identity、AUR plan（該当時）、cache未activateの
// production invocationを同じowned snapshotへ束ねる。dry-run projectionは
// このauthorityをborrowし、actual executionだけがcacheをactivateする。
// Only the CLI records the strict repository observations needed to decide
// whether logging may start. Later preparation consumes those same observations.
class SourcePolicyRootClassification {
    friend int run_moguet(int, char**);
    SourcePolicyRootClassification(const std::vector<std::string>& names, bool sync, const AppConfig& config);
    std::vector<StrictSourcePreferenceResult> preferences_;
    std::vector<std::pair<std::string, StrictRepositoryPackageQueryResult>> observations_;
    std::optional<bool> repository_only_;

public:
    std::optional<std::string> rejection(const AppConfig& config) const;
    StrictSourcePreferenceResult sync_preference(std::size_t index, const std::string& name) const {
        return index < this->preferences_.size() ? this->preferences_[index] : read_source_preference_strict(name);
    }
    StrictRepositoryPackageQueryResult repository_observation(std::size_t index, const std::string& name) const;
};

struct RemoteSourceBuildPlanFailure {
    ResolvedSourceBuildIdentity source;
    BuildPlan plan;
};

struct PreparedRemoteSourceBuild {
    ResolvedSourceBuildIdentity source;
    PreparedProductionSourceBuildInvocation invocation;
    bool remove_dependencies = false;

    PreparedRemoteSourceBuild(ResolvedSourceBuildIdentity source, std::optional<BuildPlan> plan,
                              PreparedProductionSourceBuildInvocation invocation, bool remove_dependencies = false)
        : source(std::move(source)), invocation(std::move(invocation)), remove_dependencies(remove_dependencies), plan_(std::move(plan)) {
    }
    const std::optional<BuildPlan>& aur_build_plan() const noexcept {
        return this->plan_;
    }
    void require_execution_binding(const AppConfig& config, bool collector) const;

private:
    // The cleanup owner reads the original plan. Public work-item and provider
    // projections can be compared, but cannot replace the preparation's authority.
    std::optional<BuildPlan> plan_;
    struct ExecutionBinding {
        ResolvedSourceBuildIdentity source;
        PreparedProductionSourceBuildInvocation invocation;
        bool remove_dependencies;
    };
    std::shared_ptr<const ExecutionBinding> binding_;
    void bind_original_execution() {
        this->binding_ = std::make_shared<const ExecutionBinding>(ExecutionBinding{this->source, this->invocation, this->remove_dependencies});
    }
#if defined(MOGUET_ENABLE_REMOTE_AUR_CLEANUP_COLLECTOR_TEST_HOOKS) || defined(MOGUET_ENABLE_REMOTE_AUR_CLEANUP_RUNNER_TEST_HOOKS)
    friend PreparedRemoteSourceBuild bind_cleanup_fixture_for_test(PreparedRemoteSourceBuild prepared) {
        if(prepared.invocation.review_policy != PreparedSourceReviewPolicy{})
            throw std::logic_error("Synthetic cleanup fixture cannot bind a policy invocation.");
        prepared.remove_dependencies = true;
        prepared.bind_original_execution();
        return prepared;
    }
#endif
    friend std::variant<PreparedRemoteSourceBuild, RemoteSourceBuildPlanFailure> prepare_remote_source_build(
        const std::string&, const SourceBuildEnvironment&, const AppConfig&, SourceEnvironmentEmptyValuePolicy, const SourcePolicyRootClassification*);
};

inline void PreparedRemoteSourceBuild::require_execution_binding(const AppConfig& config, bool collector) const {
    if(!this->binding_) {
        throw std::logic_error("Remote source build lacks its original preparation.");
    }
    const auto& bound = *this->binding_;
    const auto& actual = this->invocation;
    const auto& expected = bound.invocation;
    if(bound.source != this->source || this->remove_dependencies != bound.remove_dependencies ||
       (collector ? !bound.remove_dependencies || config.rm_deps : config.rm_deps != bound.remove_dependencies) ||
       actual.review_policy != expected.review_policy || actual.work_items != expected.work_items ||
       actual.selected_repository_providers != expected.selected_repository_providers ||
       actual.database_paths.root_dir != expected.database_paths.root_dir || actual.database_paths.db_path != expected.database_paths.db_path ||
       actual.cache_root != expected.cache_root || actual.local_source_authority) {
        throw std::logic_error("Remote source build no longer matches its original preparation.");
    }
    // --rmdeps belongs to the outer execution. Its build grant was prepared
    // without removal authority, exactly as it will be consumed by the collector.
    auto build_config = config;
    build_config.rm_deps = false;
    actual.require_matching_review_policy(build_config);
}

using RemoteSourceBuildPreparation = std::variant<
    PreparedRemoteSourceBuild,
    RemoteSourceBuildPlanFailure>;

// LocalBuildPlanのlocal root unitをexecution consumerへ渡さず、remote AUR
// dependency unitと全edge由来のselected repository providerだけを保持する。
// Production callerはLocalBuildPlan projectionを経ずに生成できない。
class LocalSourceBuildDependencyPreparation final {
    std::vector<ProductionSourceBuildWorkItem> remote_work_items_;
    std::vector<ProvidedDependency> selected_repository_providers_;

    LocalSourceBuildDependencyPreparation(
        std::vector<ProductionSourceBuildWorkItem> remote_work_items,
        std::vector<ProvidedDependency> selected_repository_providers) noexcept;

    friend LocalSourceBuildDependencyPreparation
    prepare_local_source_build_dependencies(
        const LocalBuildPlan& plan,
        bool use_source_build_preferences,
        bool needed);
    friend void preflight_local_source_build_dependencies(
        LocalSourceBuildDependencyPreparation& preparation,
        const AppConfig& config);
    friend PreparedProductionSourceBuildInvocation
    prepare_local_source_build_dependency_invocation(
        LocalSourceBuildDependencyPreparation preparation,
        const ValidatedCacheRoot& cache_root,
        const AppConfig& config);

public:
    LocalSourceBuildDependencyPreparation(
        const LocalSourceBuildDependencyPreparation&) = delete;
    LocalSourceBuildDependencyPreparation(
        LocalSourceBuildDependencyPreparation&&) noexcept = default;
    LocalSourceBuildDependencyPreparation& operator=(
        const LocalSourceBuildDependencyPreparation&) = delete;
    LocalSourceBuildDependencyPreparation& operator=(
        LocalSourceBuildDependencyPreparation&&) noexcept = default;
    ~LocalSourceBuildDependencyPreparation() = default;

    const std::vector<ProductionSourceBuildWorkItem>& remote_work_items()
        const noexcept;
    const std::vector<ProvidedDependency>& selected_repository_providers()
        const noexcept;

#ifdef MOGUET_ENABLE_TEST_OVERRIDES
    static LocalSourceBuildDependencyPreparation
    make_for_production_source_build_test(
        std::vector<ProductionSourceBuildWorkItem> remote_work_items,
        std::vector<ProvidedDependency> selected_repository_providers);
#endif
};

enum class SelectedRepositoryProviderTransactionStatus {
    NotRequired,
    BlockedBeforeExecution,
    Succeeded,
    Failed,
    OutcomeUnknown,
};

// provider transactionをsource work-itemへ誤帰属させず、selected identityと
// package-stateの断言可能範囲をinvocation消費後もowned snapshotとして残す。
struct SelectedRepositoryProviderTransactionResult {
    SelectedRepositoryProviderTransactionStatus status =
        SelectedRepositoryProviderTransactionStatus::NotRequired;
    std::vector<ProvidedDependency> selected_providers;
    PackageStateChange package_state_change = PackageStateChange::NoChange;
    std::optional<int> command_exit_status;
    std::optional<std::string> diagnostic;

    bool is_success() const noexcept {
        switch(status) {
            case SelectedRepositoryProviderTransactionStatus::NotRequired:
            case SelectedRepositoryProviderTransactionStatus::Succeeded:
                return true;
            case SelectedRepositoryProviderTransactionStatus::
                BlockedBeforeExecution:
            case SelectedRepositoryProviderTransactionStatus::Failed:
            case SelectedRepositoryProviderTransactionStatus::OutcomeUnknown:
                return false;
        }
        return false;
    }
};

// An explicit type selects the trusted receipt-capable execution path. The
// existing two-argument transaction API remains the default and does not gain
// a hidden helper, /run, or hook dependency.
class SelectedRepositoryProviderTrustedReceiptRequest final {
public:
    [[nodiscard]] static SelectedRepositoryProviderTrustedReceiptRequest capture_actual_installs() noexcept {
        return SelectedRepositoryProviderTrustedReceiptRequest{};
    }

    [[nodiscard]] static SelectedRepositoryProviderTrustedReceiptRequest
    capture_actual_installs(CleanupInvocationAuthority authority) noexcept {
        return SelectedRepositoryProviderTrustedReceiptRequest(
            std::move(authority));
    }

    [[nodiscard]] const std::optional<CleanupInvocationAuthority>&
    invocation_authority() const noexcept {
        return invocation_authority_;
    }

private:
    SelectedRepositoryProviderTrustedReceiptRequest() noexcept = default;
    explicit SelectedRepositoryProviderTrustedReceiptRequest(
        CleanupInvocationAuthority authority) noexcept
        : invocation_authority_(std::move(authority)) {
    }

    std::optional<CleanupInvocationAuthority> invocation_authority_;
};

// One selected-provider transaction can satisfy several BuildPlan edges. The
// token therefore remains transaction-owned while each exact decision keeps
// its own work-item attribution.
struct SelectedRepositoryProviderTrustedExecutionBinding {
    std::size_t work_item_index;
    std::size_t build_plan_edge_index;
    std::string parent_package_base;
    DependencyRequirement requirement;
    BuildPlanProvidedDependency selected_decision;
    ProvidedDependency provider;
    ProviderResolutionKind resolution;
};

// Positive selected-provider factual authority. Raw receipt/capture/result
// aggregates cannot construct this value; only the executor that ran the
// session-owned exact transaction can close it.
class SelectedRepositoryProviderTrustedExecutionEvidence final {
public:
    SelectedRepositoryProviderTrustedExecutionEvidence() = delete;
    SelectedRepositoryProviderTrustedExecutionEvidence(
        const SelectedRepositoryProviderTrustedExecutionEvidence&) = default;
    SelectedRepositoryProviderTrustedExecutionEvidence(
        SelectedRepositoryProviderTrustedExecutionEvidence&&) noexcept =
        default;
    SelectedRepositoryProviderTrustedExecutionEvidence& operator=(
        const SelectedRepositoryProviderTrustedExecutionEvidence&) = default;
    SelectedRepositoryProviderTrustedExecutionEvidence& operator=(
        SelectedRepositoryProviderTrustedExecutionEvidence&&) noexcept =
        default;
    ~SelectedRepositoryProviderTrustedExecutionEvidence() = default;

    [[nodiscard]] InvocationDependencyTransactionOwner owner() const noexcept {
        return InvocationDependencyTransactionOwner::
            SelectedRepositoryProvider;
    }
    [[nodiscard]] const CleanupInvocationAuthority& invocation_authority()
        const noexcept {
        return authority_;
    }
    [[nodiscard]] const std::string& transaction_token() const noexcept {
        return transaction_token_;
    }
    [[nodiscard]] const std::vector<
        SelectedRepositoryProviderTrustedExecutionBinding>&
    bindings() const noexcept {
        return bindings_;
    }
    [[nodiscard]] const SelectedRepositoryProviderTransactionResult&
    transaction() const noexcept {
        return transaction_;
    }
    [[nodiscard]] const TrustedAlpmReceiptCaptureResult& receipt_capture()
        const noexcept {
        return receipt_capture_;
    }
    [[nodiscard]] const std::vector<ProvidedDependency>& selected_providers()
        const noexcept {
        return transaction_.selected_providers;
    }
    [[nodiscard]] const std::vector<std::string>& actual_install_set()
        const noexcept {
        return actual_install_set_;
    }

#ifdef MOGUET_ENABLE_CLEANUP_INVOCATION_SESSION_TEST_HOOKS
    [[nodiscard]] static SelectedRepositoryProviderTrustedExecutionEvidence
    make_for_test(
        CleanupInvocationAuthority authority,
        std::string transaction_token,
        std::vector<SelectedRepositoryProviderTrustedExecutionBinding>
            bindings,
        SelectedRepositoryProviderTransactionResult transaction,
        TrustedAlpmReceiptCaptureResult receipt_capture,
        std::vector<std::string> actual_install_set) noexcept {
        return SelectedRepositoryProviderTrustedExecutionEvidence(
            std::move(authority), std::move(transaction_token),
            std::move(bindings), std::move(transaction),
            std::move(receipt_capture), std::move(actual_install_set));
    }
#endif

private:
    SelectedRepositoryProviderTrustedExecutionEvidence(
        CleanupInvocationAuthority authority,
        std::string transaction_token,
        std::vector<SelectedRepositoryProviderTrustedExecutionBinding>
            bindings,
        SelectedRepositoryProviderTransactionResult transaction,
        TrustedAlpmReceiptCaptureResult receipt_capture,
        std::vector<std::string> actual_install_set) noexcept
        : authority_(std::move(authority)),
          transaction_token_(std::move(transaction_token)),
          bindings_(std::move(bindings)),
          transaction_(std::move(transaction)),
          receipt_capture_(std::move(receipt_capture)),
          actual_install_set_(std::move(actual_install_set)) {
    }

    CleanupInvocationAuthority authority_;
    std::string transaction_token_;
    std::vector<SelectedRepositoryProviderTrustedExecutionBinding> bindings_;
    SelectedRepositoryProviderTransactionResult transaction_;
    TrustedAlpmReceiptCaptureResult receipt_capture_;
    std::vector<std::string> actual_install_set_;

    friend class SelectedRepositoryProviderTrustedReceiptExecutor;
};

// The public fields remain a non-authoritative diagnostic result. Making this
// a non-aggregate keeps the closed optional private: rewrapping a raw capture
// can never populate positive execution evidence.
class SelectedRepositoryProviderTrustedReceiptExecutionResult final {
public:
    SelectedRepositoryProviderTrustedReceiptExecutionResult() = default;
    SelectedRepositoryProviderTrustedReceiptExecutionResult(
        SelectedRepositoryProviderTransactionResult transaction,
        std::optional<TrustedAlpmReceiptCaptureResult> receipt_capture) noexcept;
    SelectedRepositoryProviderTrustedReceiptExecutionResult(
        const SelectedRepositoryProviderTrustedReceiptExecutionResult&) =
        default;
    SelectedRepositoryProviderTrustedReceiptExecutionResult(
        SelectedRepositoryProviderTrustedReceiptExecutionResult&&) noexcept =
        default;
    SelectedRepositoryProviderTrustedReceiptExecutionResult& operator=(
        const SelectedRepositoryProviderTrustedReceiptExecutionResult&) =
        default;
    SelectedRepositoryProviderTrustedReceiptExecutionResult& operator=(
        SelectedRepositoryProviderTrustedReceiptExecutionResult&&) noexcept =
        default;
    ~SelectedRepositoryProviderTrustedReceiptExecutionResult() = default;

    SelectedRepositoryProviderTransactionResult transaction;
    std::optional<TrustedAlpmReceiptCaptureResult> receipt_capture;

    [[nodiscard]] const std::optional<
        SelectedRepositoryProviderTrustedExecutionEvidence>&
    trusted_execution_evidence() const noexcept;

private:
    std::optional<SelectedRepositoryProviderTrustedExecutionEvidence>
        trusted_execution_evidence_;

    friend class SelectedRepositoryProviderTrustedReceiptExecutor;
};

#ifdef MOGUET_ENABLE_SYSTEM_SOURCE_UPGRADE_TEST_HOOKS
// phase/upgrade-allのfake-symbol binaryは#268 lower lifecycleをlinkしない。
// production factoryを公開せず、registered orchestration seamのtyped ABIだけを
// layout非依存のdoubleで保持する。
class RegisteredSourcePackageBaseExecutionResultTestDouble final {
    std::string package_base_;
    ProductionSourceBuildStagedOutcome production_outcome_;
    std::vector<PackageBaseSourceBuildSelectedResult> selected_children_;
    std::vector<ArtifactPackageIdentity> unselected_artifacts_;

public:
    RegisteredSourcePackageBaseExecutionResultTestDouble(
        std::string package_base,
        std::vector<PackageBaseSourceBuildSelectedResult>
            selected_children,
        std::vector<ArtifactPackageIdentity> unselected_artifacts,
        ProductionSourceBuildProvenance source_provenance = {})
        : package_base_(std::move(package_base)),
          production_outcome_({.source_provenance = std::move(source_provenance),
                               .build_outcome =
                                   ProductionSourceBuildCommandOutcome::Succeeded,
                               .install_outcome =
                                   ProductionSourceInstallOutcome::Succeeded}),
          selected_children_(std::move(selected_children)),
          unselected_artifacts_(std::move(unselected_artifacts)) {
    }

    const std::string& package_base() const noexcept {
        return package_base_;
    }
    const ProductionSourceBuildProvenance& source_provenance()
        const noexcept {
        return production_outcome_.source_provenance;
    }
    const ProductionSourceBuildStagedOutcome& production_outcome()
        const noexcept {
        return production_outcome_;
    }
    const std::vector<PackageBaseSourceBuildSelectedResult>&
    selected_children() const noexcept {
        return selected_children_;
    }
    const std::vector<ArtifactPackageIdentity>&
    unselected_artifacts() const noexcept {
        return unselected_artifacts_;
    }
};

class RegisteredSourcePackageBaseCleanupErrorTestDouble final
    : public std::runtime_error {
    RegisteredSourcePackageBaseExecutionResultTestDouble result_;

public:
    RegisteredSourcePackageBaseCleanupErrorTestDouble(
        RegisteredSourcePackageBaseExecutionResultTestDouble result,
        const std::string& diagnostic)
        : std::runtime_error(diagnostic), result_(std::move(result)) {
    }

    const RegisteredSourcePackageBaseExecutionResultTestDouble& result()
        const noexcept {
        return result_;
    }
};

class RegisteredSourcePackageBasePreparationErrorTestDouble final
    : public std::runtime_error {
    std::variant<
        PackageBaseArtifactIdentitySelectionFailure,
        MixedPackageBaseInstallReasonUnsupported>
        failure_;
    std::optional<ProductionSourceBuildStagedOutcome>
        production_outcome_;

public:
    RegisteredSourcePackageBasePreparationErrorTestDouble(
        PackageBaseArtifactIdentitySelectionFailure failure,
        const std::string& diagnostic,
        std::optional<ProductionSourceBuildStagedOutcome>
            production_outcome = std::nullopt)
        : std::runtime_error(diagnostic), failure_(std::move(failure)),
          production_outcome_(std::move(production_outcome)) {
    }
    RegisteredSourcePackageBasePreparationErrorTestDouble(
        MixedPackageBaseInstallReasonUnsupported failure,
        const std::string& diagnostic,
        std::optional<ProductionSourceBuildStagedOutcome>
            production_outcome = std::nullopt)
        : std::runtime_error(diagnostic), failure_(std::move(failure)),
          production_outcome_(std::move(production_outcome)) {
    }

    const PackageBaseArtifactIdentitySelectionFailure* selection_failure()
        const noexcept {
        return std::get_if<
            PackageBaseArtifactIdentitySelectionFailure>(&failure_);
    }
    const MixedPackageBaseInstallReasonUnsupported* mixed_reason_failure()
        const noexcept {
        return std::get_if<
            MixedPackageBaseInstallReasonUnsupported>(&failure_);
    }
    const std::optional<ProductionSourceBuildStagedOutcome>&
    production_outcome() const noexcept {
        return production_outcome_;
    }
};

class RegisteredSourcePackageBasePhaseErrorTestDouble final
    : public std::runtime_error {
    SeparatedPackageBaseSourceBuildFailurePhase phase_;
    std::optional<ReviewedSourceProductionFailure>
        reviewed_source_failure_;
    std::optional<PackageMetadataFailure> package_metadata_failure_;
    std::optional<ProductionSourceBuildStagedOutcome>
        production_outcome_;

public:
    RegisteredSourcePackageBasePhaseErrorTestDouble(
        SeparatedPackageBaseSourceBuildFailurePhase phase,
        const std::string& diagnostic,
        std::optional<ReviewedSourceProductionFailure>
            reviewed_source_failure = std::nullopt,
        std::optional<PackageMetadataFailure>
            package_metadata_failure = std::nullopt,
        std::optional<ProductionSourceBuildStagedOutcome>
            production_outcome = std::nullopt)
        : std::runtime_error(diagnostic), phase_(phase),
          reviewed_source_failure_(std::move(reviewed_source_failure)),
          package_metadata_failure_(
              std::move(package_metadata_failure)),
          production_outcome_(std::move(production_outcome)) {
    }

    SeparatedPackageBaseSourceBuildFailurePhase phase() const noexcept {
        return phase_;
    }
    const std::optional<ReviewedSourceProductionFailure>&
    reviewed_source_failure() const noexcept {
        return reviewed_source_failure_;
    }
    const std::optional<PackageMetadataFailure>&
    package_metadata_failure() const noexcept {
        return package_metadata_failure_;
    }
    const std::optional<ProductionSourceBuildStagedOutcome>&
    production_outcome() const noexcept {
        return production_outcome_;
    }
};

class RegisteredSourcePackageTransactionErrorTestDouble final
    : public std::runtime_error {
    PackageBaseArtifactInstallTransactionFailureKind failure_kind_;
    std::string package_base_;
    std::vector<PackageBaseArtifactInstallTransactionAttempt> attempts_;
    std::optional<int> exit_code_;
    std::optional<ProductionSourceBuildStagedOutcome>
        production_outcome_;

public:
    RegisteredSourcePackageTransactionErrorTestDouble(
        PackageBaseArtifactInstallTransactionFailureKind failure_kind,
        std::string package_base,
        std::vector<PackageBaseArtifactInstallTransactionAttempt>
            attempts,
        std::optional<int> exit_code,
        const std::string& diagnostic,
        std::optional<ProductionSourceBuildStagedOutcome>
            production_outcome = std::nullopt)
        : std::runtime_error(diagnostic), failure_kind_(failure_kind),
          package_base_(std::move(package_base)),
          attempts_(std::move(attempts)), exit_code_(exit_code),
          production_outcome_(std::move(production_outcome)) {
    }

    PackageBaseArtifactInstallTransactionFailureKind failure_kind()
        const noexcept {
        return failure_kind_;
    }
    const std::string& package_base() const noexcept {
        return package_base_;
    }
    const std::vector<PackageBaseArtifactInstallTransactionAttempt>&
    attempts() const noexcept {
        return attempts_;
    }
    const std::optional<int>& exit_code() const noexcept {
        return exit_code_;
    }
    const std::optional<ProductionSourceBuildStagedOutcome>&
    production_outcome() const noexcept {
        return production_outcome_;
    }
};

using RegisteredSourcePackageBaseExecutionResult =
    RegisteredSourcePackageBaseExecutionResultTestDouble;
using RegisteredSourcePackageBaseCleanupError =
    RegisteredSourcePackageBaseCleanupErrorTestDouble;
using RegisteredSourcePackageBasePreparationError =
    RegisteredSourcePackageBasePreparationErrorTestDouble;
using RegisteredSourcePackageBasePhaseError =
    RegisteredSourcePackageBasePhaseErrorTestDouble;
using RegisteredSourcePackageTransactionError =
    RegisteredSourcePackageTransactionErrorTestDouble;
#else
using RegisteredSourcePackageBaseExecutionResult =
    PackageBaseSourceBuildExecutionResult;
using RegisteredSourcePackageBaseCleanupError =
    SeparatedPackageBaseSourceBuildCleanupError;
using RegisteredSourcePackageBasePreparationError =
    SeparatedPackageBaseSourceBuildPreparationError;
using RegisteredSourcePackageBasePhaseError =
    SeparatedPackageBaseSourceBuildPhaseError;
using RegisteredSourcePackageTransactionError =
    PackageBaseArtifactInstallTransactionError;
#endif

// checkoutやmetadata queryより前に確認できるwork item単体のstatic契約。
void require_static_production_source_build_work_item(
    const ProductionSourceBuildWorkItem& work_item);

// generic/sync/registered source routeが所有するsingular compatibility境界。
// standalone repository routeはPackageBaseSetを使い、multipleを先頭へ潰さない。
const RequiredPackageArtifactTarget& require_singular_required_package_target(
    const ProductionSourceBuildWorkItem& work_item);

void require_supported_production_source_build_options(
    const AppConfig& config);

// Cleanup is optional independently of the completed build/install outcome.
// Missing interaction means NotRequested (or build did not reach full success).
struct RemoteSourceBuildResult {
    ProductionSourceBuildInvocationResult build_install;
    std::optional<DependencyCleanupInteractionResult> cleanup_interaction;
    std::optional<DependencyCleanupExecutionResult> cleanup_execution;

    int command_exit_status() const noexcept;
};

PreparedRemoteSourceBuild require_prepared_remote_source_build(const std::string& package_name, const SourceBuildEnvironment& custom_environment,
                                                               const AppConfig& config, SourceEnvironmentEmptyValuePolicy empty_value_policy, const SourcePolicyRootClassification* roots = nullptr);
RemoteSourceBuildResult execute_prepared_remote_source_build(PreparedRemoteSourceBuild prepared, const AppConfig& config);

RemoteSourceBuildResult build_source_target(
    const std::string& package_name,
    const SourceBuildEnvironment& custom_environment,
    const AppConfig& config,
    SourceEnvironmentEmptyValuePolicy empty_value_policy =
        SourceEnvironmentEmptyValuePolicy::Forward);

RemoteSourceBuildPreparation prepare_remote_source_build(
    const std::string& package_name,
    const SourceBuildEnvironment& custom_environment,
    const AppConfig& config,
    SourceEnvironmentEmptyValuePolicy empty_value_policy =
        SourceEnvironmentEmptyValuePolicy::Forward,
    const SourcePolicyRootClassification* roots = nullptr);

ResolvedSourceBuildIdentity resolve_source_build_identity(
    const std::string& package_name);

ResolvedSourceBuildIdentity make_repository_source_build_identity(
    const RepositoryPackagePresent& package);

// strict reader等で既にowned化したenvironmentを再readせずwork itemに射影する。
ProductionSourceBuildWorkItem prepare_resolved_source_build_work_item(
    const ResolvedSourceBuildIdentity& identity,
    SourceBuildEnvironment environment,
    bool only_if_updated,
    bool needed);
ProductionSourceBuildWorkItem prepare_resolved_source_build_work_item(
    const ResolvedSourceBuildIdentity& identity,
    SourceBuildEnvironment environment,
    bool only_if_updated,
    bool needed,
    const ProviderSelectionCallback& select_provider);

// registered system/source routeだけがsource kindに応じたlifecycle policyを
// 選ぶ。shared standalone/sync factoryの契約は変更しない。
ProductionSourceBuildWorkItem prepare_registered_source_build_work_item(
    const ResolvedSourceBuildIdentity& identity,
    SourceBuildEnvironment environment,
    const ProviderSelectionCallback& select_provider);

ProductionSourceBuildWorkItem prepare_smart_source_build_work_item(
    const std::string& package_name,
    bool only_if_updated,
    bool needed);
ProductionSourceBuildWorkItem prepare_smart_source_build_work_item(
    const std::string& package_name,
    bool only_if_updated,
    bool needed,
    const ProviderSelectionCallback& select_provider);

std::vector<ProductionSourceBuildWorkItem> prepare_aur_source_build_work_items(
    const BuildPlan& plan,
    bool use_source_build_preferences,
    bool needed);

LocalSourceBuildDependencyPreparation
prepare_local_source_build_dependencies(
    const LocalBuildPlan& plan,
    bool use_source_build_preferences,
    bool needed);

// Local planから構築したremote AUR dependency全件について、cache authorityを
// 作る前にfatal reviewed-stateを観測し、既存のsingle-consumption slotへ保持する。
void preflight_local_source_build_dependencies(
    LocalSourceBuildDependencyPreparation& preparation,
    const AppConfig& config);

PreparedProductionSourceBuildInvocation prepare_production_source_build_invocation(
    std::vector<ProductionSourceBuildWorkItem> work_items,
    const AppConfig& config);

// Runs the same mutation-free static, reviewed-source, and pacman-database
// preflight without minting an invocation that execution can consume.
ProductionSourceBuildPreparationObservation
observe_production_source_build_preparation(
    std::vector<ProductionSourceBuildWorkItem> work_items,
    const AppConfig& config);

inline ProductionSourceBuildWorkItemObservation
make_production_source_build_work_item_observation(
    const ProductionSourceBuildWorkItem& work_item) {
    const bool requires_reviewed_state =
        work_item.request.aur_review_identity.has_value();

    return ProductionSourceBuildWorkItemObservation{
        SourceBuildRequestObservation{
            work_item.request.package_name,
            work_item.request.checkout_name,
            work_item.request.git_url,
            work_item.request.custom_environment,
            work_item.request.empty_value_policy,
            work_item.request.update_baseline,
            work_item.request.installed_snapshot,
            work_item.request.only_if_updated,
            work_item.request.needed,
            work_item.request.aur_review_identity,
            requires_reviewed_state
                ? ReviewedSourceFatalStateObservationStatus::Completed
                : ReviewedSourceFatalStateObservationStatus::Inapplicable,
            work_item.request.devel_tracking_bootstrap, work_item.request.ordinary_devel_package_base},
        work_item.required_targets,
        work_item.selected_repository_providers,
        work_item.build_plan_dependency_edge_indices,
        work_item.selected_repository_provider_edge_indices,
        work_item.required_target_provenance,
        work_item.artifact_lifecycle_intent,
        work_item.repository_identity,
        work_item.uses_system_update_baseline,
        work_item.configured_repository_order};
}

// Generic production preparationのnonempty契約は維持し、local root ownerが
// 存在するこの境界だけremote AUR dependency 0件を許可する。
PreparedProductionSourceBuildInvocation
prepare_local_source_build_dependency_invocation(
    LocalSourceBuildDependencyPreparation preparation,
    const ValidatedCacheRoot& cache_root,
    const AppConfig& config);

// Higher-level operationが先に確定したcache capabilityを、generic invocation
// と全work itemへ同一snapshotとして配る。environmentは再読込しない。
void seed_production_source_build_cache(
    PreparedProductionSourceBuildInvocation& invocation,
    const ValidatedCacheRoot& cache_root);

// Execution ownerが最初のexternal mutationより前に1回だけ呼び、invocation内の
// 全work itemへ同じretained cache-root capabilityを配る。
void activate_production_source_build_cache(
    PreparedProductionSourceBuildInvocation& invocation);

// invocation全体で選択済みのofficial providerをinstalled reason authorityで
// preflightし、1回のexact pacman transactionへ渡す。新規/Dependencyは
// Dependency、既存ExplicitはExplicitを維持し、混在時はmutation前に停止する。
SelectedRepositoryProviderTransactionResult
execute_selected_repository_provider_transaction(
    const PreparedProductionSourceBuildInvocation& invocation,
    const AppConfig& config);

// Internal selected-provider transport owned by the remote AUR collector.
SelectedRepositoryProviderTrustedReceiptExecutionResult
execute_selected_repository_provider_transaction(
    const PreparedProductionSourceBuildInvocation& invocation,
    const AppConfig& config,
    SelectedRepositoryProviderTrustedReceiptRequest receipt_request);

// source-neutralなPackageBase set execution owner。required_targetsをauthorityにし、
// child別outcomeとunselected artifact identityをflattenせず返す。
SourceBuildPackageBaseExecutionResult
execute_prepared_package_base_source_build_work_item_typed(
    const ProductionSourceBuildWorkItem& work_item,
    const PacmanDatabasePaths& database_paths,
    const AppConfig& config);

SourceBuildPreparationOutcome
prepare_package_base_source_build_work_item_typed(
    const ProductionSourceBuildWorkItem& work_item,
    SourceBuildUpdatePolicy update_policy,
    const AppConfig& config);

RegisteredSourcePackageBaseExecutionResult
execute_prepared_package_base_source_build_work_item_typed(
    const ProductionSourceBuildWorkItem& work_item,
    PreparedSourceBuildNeedsBuild prepared,
    const PacmanDatabasePaths& database_paths,
    const AppConfig& config);

SourceBuildExecutionResult execute_prepared_source_build_work_item_typed(
    const ProductionSourceBuildWorkItem& work_item,
    const PacmanDatabasePaths& database_paths,
    const AppConfig& config);

// nulloptはgeneric only-if-updatedの正常skip。update runner用work itemは
// only_if_updated=falseなので、artifact install outcomeを必ず要求できる。
std::optional<ArtifactInstallExecutionOutcome>
execute_prepared_source_build_work_item(
    const ProductionSourceBuildWorkItem& work_item,
    const PacmanDatabasePaths& database_paths,
    const AppConfig& config);

// lifecycle intentがSetならsource-neutral set owner、それ以外はroute ownerが
// 検証済みのsingular compatibilityへroutingする。DB snapshotを再queryしない。
// AuthoritativePartial returns the live result without an exception and stops
// the suffix. Callers must inspect is_success()/command_exit_status(). Existing
// thrown failures still use ProductionSourceBuildInvocationError.
ProductionSourceBuildInvocationResult execute_prepared_source_build_invocation(
    PreparedProductionSourceBuildInvocation invocation,
    const AppConfig& config);

// Closed remote-AUR collector entry. The collector owns the invocation/session
// and this function cannot mint or accept independent cleanup evidence.
ProductionSourceBuildInvocationResult
execute_prepared_remote_aur_cleanup_invocation(
    RemoteAurCleanupCandidateCollector& collector,
    const AppConfig& config);

#ifdef MOGUET_ENABLE_SOURCE_INVOCATION_EXECUTION_TEST_HOOKS
// Test profile replaces only invocation dispatch, not the aggregation loop.
// Callbacks must run real execution producers when testing authoritative results.
struct SourceInvocationExecutionTestHooks {
    std::function<SourceBuildExecutionResult(const ProductionSourceBuildWorkItem&, const PacmanDatabasePaths&, const AppConfig&)> singular;
    std::function<SourceBuildPackageBaseExecutionResult(const ProductionSourceBuildWorkItem&, const PacmanDatabasePaths&, const AppConfig&)> package_base;
};
void set_source_invocation_execution_test_hooks(SourceInvocationExecutionTestHooks hooks);
#endif

ProductionSourceBuildWorkItem prepare_registered_recipe_source_build_work_item(
    const ResolvedSourceBuildIdentity& identity, SourceBuildEnvironment environment,
    const ProviderSelectionCallback& select_provider, const AurRecipeMetadataSet& recipes);
