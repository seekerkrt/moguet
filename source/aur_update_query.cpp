#include "aur_update_query.hpp"

#include "aur_rpc.hpp"
#include "aur_devel_update.hpp"
#include "localization.hpp"
#include "logging.hpp"
#include "package_metadata.hpp"
#include "dependency_constraint.hpp"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <unistd.h>

// installed foreign package inventoryから、read-only AUR queryとversion比較を経て
// pureなAurUpdatePlanを組み立てるconsumer。
namespace {

constexpr std::size_t AUR_INFO_BATCH_SIZE = 100;

// Linux MAX_ARG_STRLEN (linux/binfmts.h) applies to the entire sh -c
// argument, including its NUL. Preserve that limit without constructing it.
// Environment size and process resource failures are not version properties.
bool fits_legacy_comparison_command(const std::string& remote, const std::string& installed) {
    constexpr std::size_t MAX_ARGUMENT_PAGES = 32;
    constexpr std::size_t FIXED_BYTES = sizeof("vercmp '' ''");
    const long page_size = sysconf(_SC_PAGESIZE);
    if(page_size <= 0 || std::cmp_greater(page_size, std::numeric_limits<std::size_t>::max() / MAX_ARGUMENT_PAGES))
        return false;

    std::size_t remaining = static_cast<std::size_t>(page_size) * MAX_ARGUMENT_PAGES - FIXED_BYTES;
    for(const auto* version : {&remote, &installed}) {
        if(version->size() > remaining) return false;
        remaining -= version->size();
        // shell_words::quote replaced each apostrophe with four bytes.
        const auto quotes = static_cast<std::size_t>(std::count(version->begin(), version->end(), '\''));
        if(quotes > remaining / 3) return false;
        remaining -= quotes * 3;
    }
    return true;
}

} // namespace

AurVersionRelation compare_aur_versions(
    const std::string& aur_version, const std::string& installed_version) {
    // Only argv[1] selected vercmp help. Never compare a truncated C string.
    if(aur_version.empty() || installed_version.empty() ||
       aur_version == "-h" || aur_version == "--help" ||
       !fits_legacy_comparison_command(aur_version, installed_version) ||
       aur_version.find('\0') != std::string::npos || installed_version.find('\0') != std::string::npos)
        return AurVersionRelation::Unavailable;

    switch(compare_arch_package_versions(aur_version, installed_version)) {
        case ArchVersionOrdering::Less: return AurVersionRelation::OlderThanInstalled;
        case ArchVersionOrdering::Equal: return AurVersionRelation::SameAsInstalled;
        case ArchVersionOrdering::Greater: return AurVersionRelation::NewerThanInstalled;
    }
    return AurVersionRelation::Unavailable;
}

namespace {

std::vector<AurUpdatePlanInput> make_plan_inputs(
    const ForeignPackageInventory& installed_packages,
    const std::map<std::string, AurPackageInfo>& aur_packages,
    const std::set<std::string>& metadata_unavailable_packages) {
    std::vector<AurUpdatePlanInput> inputs;
    inputs.reserve(installed_packages.size());

    // POLICY(#266): lookup containerのkey順ではなく、inventory順をplanの正本にする。
    for(const auto& installed_package : installed_packages) {
        auto aur_package = aur_packages.find(installed_package.name);
        AurUpdateMetadataResult aur_metadata = AurUpdateMetadataNotFound{};
        if(metadata_unavailable_packages.contains(installed_package.name)) {
            aur_metadata = AurUpdateMetadataUnavailable{};
        } else if(aur_package != aur_packages.end()) {
            aur_metadata = AurUpdateRemotePackage{
                aur_package->second.Name,
                aur_package->second.PackageBase,
                aur_package->second.Version,
                compare_aur_versions(
                    aur_package->second.Version,
                    installed_package.version)};
        }

        inputs.push_back(AurUpdatePlanInput{
            installed_package.name,
            installed_package.version,
            installed_package.reason,
            std::move(aur_metadata)});
    }

    return inputs;
}

} // namespace

AurUpdateQueryResult query_installed_aur_updates(AurUpdateQueryPolicy policy) {
    PacmanRepositoryConfiguration configuration =
        resolve_pacman_repository_configuration();
    ForeignPackageInventoryResult inventory_result =
        query_foreign_package_inventory(configuration);
    if(const auto* failure =
           std::get_if<PackageMetadataFailure>(&inventory_result)) {
        // POLICY(#266): inventory failureは正常なempty inventoryへ落とさない。
        // AUR RPC開始前にfatal errorとしてCLI境界へ伝播する。
        throw PackageMetadataError(*failure);
    }

    ForeignPackageInventory installed_packages =
        std::get<ForeignPackageInventory>(std::move(inventory_result));
    return query_aur_updates_for_foreign_inventory(
        std::move(installed_packages), policy);
}

AurUpdateQueryResult query_aur_updates_for_foreign_inventory(
    ForeignPackageInventory installed_packages, AurUpdateQueryPolicy policy) {
    if(policy != AurUpdateQueryPolicy::VersionOnly && policy != AurUpdateQueryPolicy::TrackingEnabled)
        throw std::logic_error("Unknown AUR update query policy.");
    if(installed_packages.empty()) return {};

    std::vector<std::string> package_names;
    package_names.reserve(installed_packages.size());
    for(const auto& installed_package : installed_packages) {
        package_names.push_back(installed_package.name);
    }

    Logger::info(localization::format_translated_message(
        // TRANSLATORS: The placeholders are the AUR project identity and a package count.
        "Checking {} updates for {} foreign packages...", "AUR",
        installed_packages.size()));

    std::map<std::string, AurPackageInfo> aur_packages;
    std::set<std::string> metadata_unavailable_packages;
    std::vector<AurUpdateQueryFailure> recoverable_failures;
    for(std::size_t offset = 0; offset < package_names.size();
        offset += AUR_INFO_BATCH_SIZE) {
        std::size_t end =
            std::min(offset + AUR_INFO_BATCH_SIZE, package_names.size());
        Logger::info(localization::format_translated_message(
            // TRANSLATORS: The placeholders are the AUR project identity,
            // first package number, last package number, and total package count.
            "Fetching {} info for packages {}-{} of {}...", "AUR",
            offset + 1, end, package_names.size()));

        std::vector<std::string> batch(
            package_names.begin() + offset, package_names.begin() + end);
        try {
            std::map<std::string, AurPackageInfo> batch_results =
                AurClient::info_many(batch);
            if(batch_results.empty()) {
                // POLICY(#266): non-empty partial responseは追加queryせず正本とする。
                // 全件emptyの場合だけstrict queryでabsenceとtransport failureを分ける。
                Logger::warn(localization::format_translated_message(
                    // TRANSLATORS: AUR is a runtime project identity.
                    "Bulk {} info returned no results. Falling back to per-package checks for this batch.",
                    "AUR"));
                for(const auto& package_name : batch) {
                    std::optional<AurPackageInfo> aur_package =
                        AurClient::info_strict(package_name);
                    if(aur_package.has_value()) {
                        batch_results[aur_package->Name] = aur_package.value();
                    }
                }
            }
            aur_packages.insert(batch_results.begin(), batch_results.end());
        } catch(const AurRpcResponseError&) {
            // schema/semantic violationはrecoverableなtransport failureへ落とさない。
            throw;
        } catch(const std::exception& error) {
            Logger::error(localization::format_translated_message(
                // TRANSLATORS: The placeholders are the AUR project identity and an upstream failure detail.
                "Failed to fetch {} info: {}", "AUR", error.what()));
            metadata_unavailable_packages.insert(batch.begin(), batch.end());
            recoverable_failures.push_back(
                AurUpdateQueryFailure{batch, error.what()});
        }
    }

    std::vector<AurUpdatePlanInput> inputs = make_plan_inputs(
        installed_packages, aur_packages, metadata_unavailable_packages);
    AurUpdateQueryResult result{make_aur_update_plan(inputs), std::move(recoverable_failures), {}};
    if(policy == AurUpdateQueryPolicy::VersionOnly) {
        // Preserve suffix evidence without turning unobserved Git revisions
        // into NotApplicable/UpToDate or converting an observed failure.
        for(auto& entry : result.plan.entries)
            entry.devel_assessment_origin = AurDevelAssessmentOrigin::DisabledByPolicy;
    } else {
        result.devel_observations = refine_aur_devel_updates(result.plan);
    }
    for(const auto& entry : result.plan.entries) {
        if(aur_update_basis(entry) == AurUpdateBasis::GitRevision)
            Logger::info(localization::format_translated_message(
                // TRANSLATORS: The placeholders are the literal tool name "Git" and a package name.
                "{} revision update available: {} (package-version decision unchanged).", "Git", entry.installed_name));
    }
    return result;
}
