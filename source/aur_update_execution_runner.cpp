#include "review_recipe_patch_save.hpp"
#include "aur_update_execution_runner.hpp"
#include "git_remote_revision_observer.hpp"
#include "app_config.hpp"
#include "devel_tracking_bootstrap.hpp"
#include <unistd.h>

#include "interactive_confirmation.hpp"
#include "localization.hpp"
#include "trusted_cache.hpp"

#include <algorithm>
#include <exception>
#include <iterator>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace {
#ifdef MOGUET_ENABLE_AUR_UPDATE_EXECUTION_RUNNER_TEST_HOOKS
AurUpdateNonBootstrapExecutionTestHook g_non_bootstrap_execution_hook;
AurUpdateReviewFenceTestHook g_review_fence_hook;
#endif

constexpr std::string_view AUR_SERVICE_NAME = "AUR";
constexpr std::string_view PACKAGE_BASE_FIELD_NAME = "PackageBase";

std::string unknown_exception_diagnostic() {
    return localization::format_translated_message(
        // TRANSLATORS: {} is the literal service name "AUR".
        "Prepared {} update source-build work item failed with an unknown exception.",
        AUR_SERVICE_NAME);
}

template <typename Value>
bool has_duplicate_value(const std::vector<Value>& values) noexcept {
    for(std::size_t index = 0; index < values.size(); ++index) {
        if(std::find(values.begin(), values.begin() + index, values[index]) !=
           values.begin() + index) {
            return true;
        }
    }
    return false;
}

template <typename Value>
void add_unique(std::vector<Value>& values, const Value& value) {
    if(std::find(values.begin(), values.end(), value) == values.end()) {
        values.push_back(value);
    }
}

bool is_known_desired_install_reason(DesiredInstallReason reason) noexcept {
    return reason == DesiredInstallReason::Explicit ||
           reason == DesiredInstallReason::Dependency;
}

bool is_known_package_role(PackageRole role) noexcept {
    switch(role) {
        case PackageRole::Root:
        case PackageRole::RuntimeDependency:
        case PackageRole::BuildDependency:
        case PackageRole::CheckDependency:
            return true;
    }
    return false;
}

bool same_required_target(
    const RequiredPackageArtifactTarget& lhs,
    const RequiredPackageArtifactTarget& rhs) noexcept {
    return lhs.package_base == rhs.package_base &&
           lhs.package_name == rhs.package_name &&
           lhs.desired_reason == rhs.desired_reason &&
           lhs.expected_full_version == rhs.expected_full_version &&
           lhs.automatic_version_update == rhs.automatic_version_update;
}

std::vector<std::string> required_package_names(
    const ProductionSourceBuildWorkItem& work_item) {
    std::vector<std::string> package_names;
    package_names.reserve(work_item.required_targets.size());
    for(const auto& target : work_item.required_targets) {
        package_names.push_back(target.package_name);
    }
    return package_names;
}

void require_valid_prepared_child_attribution(
    const ProductionSourceBuildWorkItem& work_item,
    const AurUpdatePreparedWorkItemAttribution& attribution) {
    if(attribution.required_target_attributions.size() !=
       work_item.required_targets.size()) {
        throw std::logic_error(localization::format_translated_message(
            // TRANSLATORS: {} is the literal service name "AUR".
            "Prepared {} update source-build child correlation count is inconsistent.",
            AUR_SERVICE_NAME));
    }

    std::vector<std::size_t> aggregate_update_plan_indices;
    std::vector<RootTargetIdentity> aggregate_roots;
    std::set<std::string> package_names;
    for(std::size_t child_index = 0;
        child_index < work_item.required_targets.size(); ++child_index) {
        const RequiredPackageArtifactTarget& required_target =
            work_item.required_targets[child_index];
        const AurUpdateRequiredTargetAttribution& child =
            attribution.required_target_attributions[child_index];
        if(!same_required_target(required_target, child.required_target) ||
           child.required_target.package_base != attribution.package_base ||
           child.affected_update_plan_indices.empty() ||
           child.affected_roots.empty() || child.roles.empty() ||
           has_duplicate_value(child.affected_update_plan_indices) ||
           has_duplicate_value(child.affected_roots) ||
           has_duplicate_value(child.roles) ||
           !is_known_desired_install_reason(
               child.required_target.desired_reason) ||
           !std::all_of(
               child.roles.begin(), child.roles.end(),
               is_known_package_role) ||
           !package_names.insert(child.required_target.package_name).second) {
            throw std::logic_error(localization::format_translated_message(
                // TRANSLATORS: {} is the literal service name "AUR".
                "Prepared {} update source-build required child attribution is inconsistent.",
                AUR_SERVICE_NAME));
        }
        for(const std::size_t update_plan_index :
            child.affected_update_plan_indices) {
            add_unique(aggregate_update_plan_indices, update_plan_index);
        }
        for(const auto& root : child.affected_roots) {
            add_unique(aggregate_roots, root);
        }
    }

    if(aggregate_update_plan_indices !=
           attribution.affected_update_plan_indices ||
       aggregate_roots != attribution.affected_roots) {
        throw std::logic_error(localization::format_translated_message(
            // TRANSLATORS: {} is the literal service name "AUR".
            "Prepared {} update source-build aggregate child attribution is inconsistent.",
            AUR_SERVICE_NAME));
    }
}

void require_valid_prepared_invocation(
    const PreparedAurUpdateSourceBuildInvocation& invocation,
    const PreparedProductionSourceBuildInvocation& production_invocation) {
    if(!invocation.is_valid()) {
        throw std::logic_error(localization::format_translated_message(
            // TRANSLATORS: {} is the literal service name "AUR".
            "Prepared {} update source-build invocation is invalid or has already been consumed.",
            AUR_SERVICE_NAME));
    }

    const std::vector<AurUpdatePreparedWorkItemAttribution>& attributions =
        invocation.work_item_attributions();
    if(production_invocation.work_items.empty() ||
       attributions.size() != production_invocation.work_items.size()) {
        throw std::logic_error(localization::format_translated_message(
            // TRANSLATORS: {} is the literal service name "AUR".
            "Prepared {} update source-build invocation correlation count is inconsistent.",
            AUR_SERVICE_NAME));
    }

    for(std::size_t index = 0;
        index < production_invocation.work_items.size(); ++index) {
        const ProductionSourceBuildWorkItem& work_item =
            production_invocation.work_items[index];
        const AurUpdatePreparedWorkItemAttribution& attribution =
            attributions[index];

        require_static_production_source_build_work_item(work_item);
        const bool is_singular = work_item.required_targets.size() == 1;
        if(attribution.invocation_work_item_index != index ||
           (index > 0 &&
            attribution.build_plan_order_index <=
                attributions[index - 1].build_plan_order_index) ||
           attribution.package_base.empty() ||
           attribution.package_base != work_item.request.checkout_name ||
           attribution.affected_update_plan_indices.empty() ||
           attribution.affected_roots.empty() ||
           has_duplicate_value(attribution.affected_update_plan_indices) ||
           has_duplicate_value(attribution.affected_roots) ||
           (is_singular &&
            attribution.package_name !=
                work_item.required_targets.front().package_name) ||
           (!is_singular && !attribution.package_name.empty()) ||
           attribution.package_name != work_item.request.package_name) {
            throw std::logic_error(localization::format_translated_message(
                // TRANSLATORS: {} is the literal service name "AUR".
                "Prepared {} update source-build invocation work-item correlation is inconsistent.",
                AUR_SERVICE_NAME));
        }
        require_valid_prepared_child_attribution(work_item, attribution);
    }
}

AurUpdateChildExecutionResult make_not_attempted_child_result(
    const AurUpdatePreparedWorkItemAttribution& attribution,
    std::size_t child_index) {
    const AurUpdateRequiredTargetAttribution& child =
        attribution.required_target_attributions[child_index];
    return AurUpdateChildExecutionResult{
        .work_item_index = attribution.invocation_work_item_index,
        .build_plan_order_index = attribution.build_plan_order_index,
        .required_child_index = child_index,
        .package_base = child.required_target.package_base,
        .required_package_name = child.required_target.package_name,
        .desired_install_reason = child.required_target.desired_reason,
        .affected_update_plan_indices =
            child.affected_update_plan_indices,
        .affected_roots = child.affected_roots,
        .roles = child.roles,
        .selected_artifact = std::nullopt,
        .status = AurUpdateChildExecutionStatus::NotAttempted,
    };
}

AurUpdateWorkItemExecutionResult make_not_attempted_result(
    const ProductionSourceBuildWorkItem& work_item,
    const AurUpdatePreparedWorkItemAttribution& attribution) {
    std::vector<AurUpdateChildExecutionResult> child_results;
    child_results.reserve(attribution.required_target_attributions.size());
    for(std::size_t child_index = 0;
        child_index < attribution.required_target_attributions.size();
        ++child_index) {
        child_results.push_back(
            make_not_attempted_child_result(attribution, child_index));
    }

    return AurUpdateWorkItemExecutionResult{
        .work_item_index = attribution.invocation_work_item_index,
        .build_plan_order_index = attribution.build_plan_order_index,
        .package_name = attribution.package_name,
        .package_base = attribution.package_base,
        .plan_package_names = required_package_names(work_item),
        .affected_update_plan_indices =
            attribution.affected_update_plan_indices,
        .affected_roots = attribution.affected_roots,
        .production_outcome = std::nullopt,
        .child_results = std::move(child_results),
        .unselected_artifacts = {},
        .transaction_failure = std::nullopt,
        .status = AurUpdateWorkItemExecutionStatus::NotAttempted,
        .failure_kind =
            AurUpdateWorkItemFailureKind::PriorWorkItemStopped,
        .failure_detail = std::monostate{},
        .diagnostic = std::nullopt,
    };
}

AurUpdateExecutionCorrelationFailure correlation_failure(
    AurUpdateExecutionCorrelationFailureReason reason,
    std::string diagnostic,
    std::optional<std::size_t> required_child_index = std::nullopt,
    std::optional<std::string> package_name = std::nullopt) {
    return AurUpdateExecutionCorrelationFailure{
        reason,
        required_child_index,
        std::move(package_name),
        std::move(diagnostic)};
}

std::optional<AurUpdateExecutionCorrelationFailure>
validate_completed_package_base_result(
    const PackageBaseSourceBuildExecutionResult& completed,
    const AurUpdateWorkItemExecutionResult& planned) {
    if(completed.package_base() != planned.package_base) {
        return correlation_failure(
            AurUpdateExecutionCorrelationFailureReason::
                PackageBaseMismatch,
            localization::format_translated_message(
                // TRANSLATORS: Both placeholders are the literal field
                // name "PackageBase".
                "{} source-build result does not match the prepared {}.",
                PACKAGE_BASE_FIELD_NAME,
                PACKAGE_BASE_FIELD_NAME));
    }

    const auto& selected = completed.selected_children();
    if(selected.size() != planned.child_results.size()) {
        const bool is_missing = selected.size() < planned.child_results.size();
        return correlation_failure(
            is_missing
                ? AurUpdateExecutionCorrelationFailureReason::
                      MissingSelectedChild
                : AurUpdateExecutionCorrelationFailureReason::
                      ExtraSelectedChild,
            localization::format_translated_message(
                // TRANSLATORS: {} is the literal field name "PackageBase".
                "{} source-build selected child count does not match the prepared required children.",
                PACKAGE_BASE_FIELD_NAME));
    }

    std::set<std::string> selected_names;
    for(std::size_t child_index = 0; child_index < selected.size();
        ++child_index) {
        const PackageBaseSourceBuildSelectedResult& actual =
            selected[child_index];
        const AurUpdateChildExecutionResult& expected =
            planned.child_results[child_index];
        if(!selected_names.insert(actual.identity.package_name).second) {
            return correlation_failure(
                AurUpdateExecutionCorrelationFailureReason::
                    DuplicateSelectedChild,
                localization::format_translated_message(
                    // TRANSLATORS: {} is the literal field name "PackageBase".
                    "{} source-build result contains a duplicate selected child.",
                    PACKAGE_BASE_FIELD_NAME),
                child_index, actual.identity.package_name);
        }
        if(actual.identity.package_name != expected.required_package_name) {
            return correlation_failure(
                AurUpdateExecutionCorrelationFailureReason::
                    SelectedArtifactIdentityMismatch,
                localization::translate_message(
                    "Selected artifact identity does not match the prepared required child order."),
                child_index, actual.identity.package_name);
        }
        if(actual.identity.full_version.empty()) {
            return correlation_failure(
                AurUpdateExecutionCorrelationFailureReason::
                    EmptySelectedArtifactVersion,
                localization::translate_message(
                    "Selected artifact result has an empty full version."),
                child_index, actual.identity.package_name);
        }
        if(actual.desired_reason != expected.desired_install_reason) {
            return correlation_failure(
                AurUpdateExecutionCorrelationFailureReason::
                    DesiredInstallReasonMismatch,
                localization::translate_message(
                    "Selected artifact desired install reason does not match preparation."),
                child_index, actual.identity.package_name);
        }
        switch(actual.outcome) {
            case ArtifactInstallExecutionOutcome::Installed:
            case ArtifactInstallExecutionOutcome::SkippedAsNeeded:
                break;
            default:
                return correlation_failure(
                    AurUpdateExecutionCorrelationFailureReason::
                        UnknownChildOutcome,
                    localization::translate_message(
                        "Selected artifact result has an unknown execution outcome."),
                    child_index, actual.identity.package_name);
        }
    }

    std::set<std::string> unselected_names;
    for(const ArtifactPackageIdentity& identity :
        completed.unselected_artifacts()) {
        if(identity.package_name.empty() || identity.full_version.empty()) {
            return correlation_failure(
                AurUpdateExecutionCorrelationFailureReason::
                    InvalidUnselectedArtifactIdentity,
                localization::translate_message(
                    "Unselected artifact identity has an empty package name or full version."),
                std::nullopt, identity.package_name);
        }
        if(selected_names.contains(identity.package_name)) {
            return correlation_failure(
                AurUpdateExecutionCorrelationFailureReason::
                    SelectedAndUnselectedIdentityOverlap,
                localization::translate_message(
                    "Unselected artifact identity overlaps a selected child."),
                std::nullopt, identity.package_name);
        }
        if(!unselected_names.insert(identity.package_name).second) {
            return correlation_failure(
                AurUpdateExecutionCorrelationFailureReason::
                    DuplicateUnselectedArtifactIdentity,
                localization::format_translated_message(
                    // TRANSLATORS: {} is the literal field name "PackageBase".
                    "{} source-build result contains a duplicate unselected artifact identity.",
                    PACKAGE_BASE_FIELD_NAME),
                std::nullopt, identity.package_name);
        }
    }
    return std::nullopt;
}

std::optional<AurUpdateExecutionCorrelationFailure>
validate_package_transaction_failure(
    const PackageBaseArtifactInstallTransactionError& error,
    const AurUpdateWorkItemExecutionResult& planned) {
    if(error.package_base() != planned.package_base) {
        return correlation_failure(
            AurUpdateExecutionCorrelationFailureReason::
                PackageBaseMismatch,
            localization::format_translated_message(
                // TRANSLATORS: {} is the literal field name "PackageBase".
                "Package transaction failure does not match the prepared {}.",
                PACKAGE_BASE_FIELD_NAME));
    }
    if(error.attempts().size() != planned.child_results.size()) {
        return correlation_failure(
            error.attempts().size() < planned.child_results.size()
                ? AurUpdateExecutionCorrelationFailureReason::
                      MissingSelectedChild
                : AurUpdateExecutionCorrelationFailureReason::
                      ExtraSelectedChild,
            localization::translate_message(
                "Package transaction attempt count does not match the prepared required children."));
    }

    std::set<std::string> attempted_names;
    for(std::size_t child_index = 0;
        child_index < error.attempts().size(); ++child_index) {
        const PackageBaseArtifactInstallTransactionAttempt& attempt =
            error.attempts()[child_index];
        const AurUpdateChildExecutionResult& expected =
            planned.child_results[child_index];
        if(!attempted_names.insert(attempt.identity.package_name).second) {
            return correlation_failure(
                AurUpdateExecutionCorrelationFailureReason::
                    DuplicateSelectedChild,
                localization::translate_message(
                    "Package transaction failure contains a duplicate attempted child."),
                child_index, attempt.identity.package_name);
        }
        if(attempt.identity.package_name != expected.required_package_name) {
            return correlation_failure(
                AurUpdateExecutionCorrelationFailureReason::
                    SelectedArtifactIdentityMismatch,
                localization::translate_message(
                    "Package transaction attempted identity does not match the prepared required child order."),
                child_index, attempt.identity.package_name);
        }
        if(attempt.identity.full_version.empty()) {
            return correlation_failure(
                AurUpdateExecutionCorrelationFailureReason::
                    EmptySelectedArtifactVersion,
                localization::translate_message(
                    "Package transaction attempt has an empty full version."),
                child_index, attempt.identity.package_name);
        }
        if(attempt.desired_reason != expected.desired_install_reason) {
            return correlation_failure(
                AurUpdateExecutionCorrelationFailureReason::
                    DesiredInstallReasonMismatch,
                localization::translate_message(
                    "Package transaction attempt desired reason does not match preparation."),
                child_index, attempt.identity.package_name);
        }
    }
    return std::nullopt;
}

AurUpdatePackageTransactionFailureCategory map_transaction_failure_kind(
    PackageBaseArtifactInstallTransactionFailureKind kind) noexcept {
    switch(kind) {
        case PackageBaseArtifactInstallTransactionFailureKind::NonzeroExit:
            return AurUpdatePackageTransactionFailureCategory::CommandFailed;
        case PackageBaseArtifactInstallTransactionFailureKind::ProcessException:
            return AurUpdatePackageTransactionFailureCategory::
                CommandExecutionFailed;
        case PackageBaseArtifactInstallTransactionFailureKind::UnknownException:
            return AurUpdatePackageTransactionFailureCategory::Other;
    }
    return AurUpdatePackageTransactionFailureCategory::Other;
}

AurUpdateSourceBuildFailureCategory map_source_build_failure_phase(
    SeparatedPackageBaseSourceBuildFailurePhase phase) noexcept {
    switch(phase) {
        case SeparatedPackageBaseSourceBuildFailurePhase::Build:
            return AurUpdateSourceBuildFailureCategory::Build;
        case SeparatedPackageBaseSourceBuildFailurePhase::ArtifactValidation:
            return AurUpdateSourceBuildFailureCategory::ArtifactValidation;
        case SeparatedPackageBaseSourceBuildFailurePhase::ArtifactIdentity:
            return AurUpdateSourceBuildFailureCategory::ArtifactIdentity;
        case SeparatedPackageBaseSourceBuildFailurePhase::InstallPreparation:
            return AurUpdateSourceBuildFailureCategory::InstallPreparation;
        case SeparatedPackageBaseSourceBuildFailurePhase::InstallTransaction:
            return AurUpdateSourceBuildFailureCategory::InstallTransaction;
    }
    return AurUpdateSourceBuildFailureCategory::Other;
}

AurUpdateChildExecutionStatus completed_child_status(
    ArtifactInstallExecutionOutcome outcome,
    bool cleanup_failed) {
    switch(outcome) {
        case ArtifactInstallExecutionOutcome::Installed:
            return cleanup_failed
                       ? AurUpdateChildExecutionStatus::InstalledCleanupFailed
                       : AurUpdateChildExecutionStatus::Installed;
        case ArtifactInstallExecutionOutcome::SkippedAsNeeded:
            return cleanup_failed
                       ? AurUpdateChildExecutionStatus::SkippedAsNeededCleanupFailed
                       : AurUpdateChildExecutionStatus::SkippedAsNeeded;
    }
    throw std::logic_error(localization::translate_message(
        "Unknown artifact install execution outcome."));
}

void promote_completed_result(
    AurUpdateWorkItemExecutionResult& work_item_result,
    PackageBaseSourceBuildExecutionResult completed,
    bool cleanup_failed) {
    work_item_result.production_outcome =
        completed.production_outcome();
    std::vector<PackageBaseSourceBuildSelectedResult> selected_children =
        std::move(completed).release_selected_children();
    std::vector<ArtifactPackageIdentity> unselected_artifacts =
        std::move(completed).release_unselected_artifacts();
    bool installed_any = false;
    for(std::size_t child_index = 0;
        child_index < selected_children.size(); ++child_index) {
        PackageBaseSourceBuildSelectedResult& selected =
            selected_children[child_index];
        AurUpdateChildExecutionResult& child =
            work_item_result.child_results[child_index];
        child.selected_artifact.emplace(std::move(selected.identity));
        child.status = completed_child_status(
            selected.outcome, cleanup_failed);
        installed_any = installed_any ||
                        selected.outcome == ArtifactInstallExecutionOutcome::Installed;
    }
    work_item_result.unselected_artifacts = std::move(unselected_artifacts);
    work_item_result.status = cleanup_failed
                                  ? (installed_any
                                         ? AurUpdateWorkItemExecutionStatus::
                                               UpdatedCleanupFailed
                                         : AurUpdateWorkItemExecutionStatus::
                                               NoChangeCleanupFailed)
                                  : (installed_any ? AurUpdateWorkItemExecutionStatus::Updated
                                                   : AurUpdateWorkItemExecutionStatus::NoChange);
    work_item_result.failure_kind = cleanup_failed
                                        ? AurUpdateWorkItemFailureKind::
                                              CleanupFailedAfterPackageTransaction
                                        : AurUpdateWorkItemFailureKind::None;
    work_item_result.failure_detail = std::monostate{};
}

void record_correlation_failure(
    AurUpdateWorkItemExecutionResult& work_item_result,
    AurUpdateExecutionCorrelationFailure failure) {
    work_item_result.status = AurUpdateWorkItemExecutionStatus::Failed;
    work_item_result.failure_kind =
        AurUpdateWorkItemFailureKind::BuildOrInstallFailed;
    work_item_result.diagnostic = failure.diagnostic;
    work_item_result.failure_detail.emplace<
        AurUpdateExecutionCorrelationFailure>(std::move(failure));
}

std::optional<AurUpdateExecutionCorrelationFailure>
validate_preparation_failure(
    const SeparatedPackageBaseSourceBuildPreparationError& error,
    const AurUpdateWorkItemExecutionResult& planned) {
    const std::string* failure_package_base = nullptr;
    if(const auto* guard = error.version_guard_failure()) {
        failure_package_base = &guard->package_base;
        if(std::none_of(planned.child_results.begin(), planned.child_results.end(), [&](const auto& child) { return child.required_package_name == guard->package_name; }))
            return correlation_failure(AurUpdateExecutionCorrelationFailureReason::SelectedArtifactIdentityMismatch,
                                       "Automatic Version guard failure does not match a prepared selected child.", std::nullopt, guard->package_name);
    } else if(const auto* selection = error.selection_failure()) {
        failure_package_base = &selection->package_base;
    } else if(const auto* mixed = error.mixed_reason_failure()) {
        failure_package_base = &mixed->package_base;
    }

    if(failure_package_base == nullptr ||
       *failure_package_base == planned.package_base) {
        return std::nullopt;
    }
    return correlation_failure(
        AurUpdateExecutionCorrelationFailureReason::PackageBaseMismatch,
        localization::format_translated_message(
            // TRANSLATORS: Both placeholders are the literal field
            // name "PackageBase".
            "{} install preparation failure does not match the prepared {}.",
            PACKAGE_BASE_FIELD_NAME,
            PACKAGE_BASE_FIELD_NAME),
        std::nullopt, *failure_package_base);
}

void record_preparation_failure(
    AurUpdateWorkItemExecutionResult& work_item_result,
    const SeparatedPackageBaseSourceBuildPreparationError& error) {
    work_item_result.status = AurUpdateWorkItemExecutionStatus::Failed;
    work_item_result.failure_kind =
        AurUpdateWorkItemFailureKind::BuildOrInstallFailed;
    work_item_result.diagnostic = error.what();
    work_item_result.production_outcome = error.production_outcome();
    if(const auto* guard = error.version_guard_failure()) {
        work_item_result.failure_detail.emplace<AutomaticAurVersionGuardFailure>(*guard);
    } else if(const auto* selection = error.selection_failure()) {
        work_item_result.failure_detail.emplace<
            PackageBaseArtifactIdentitySelectionFailure>(*selection);
    } else if(const auto* mixed = error.mixed_reason_failure()) {
        work_item_result.failure_detail.emplace<
            MixedPackageBaseInstallReasonUnsupported>(*mixed);
    } else {
        work_item_result.failure_detail.emplace<
            AurUpdateSourceBuildFailureSnapshot>(
            AurUpdateSourceBuildFailureSnapshot{
                AurUpdateSourceBuildFailureCategory::Other,
                error.what(), std::nullopt});
    }
}

void record_phase_failure(
    AurUpdateWorkItemExecutionResult& work_item_result,
    const SeparatedPackageBaseSourceBuildPhaseError& error) {
    work_item_result.status = AurUpdateWorkItemExecutionStatus::Failed;
    work_item_result.failure_kind =
        AurUpdateWorkItemFailureKind::BuildOrInstallFailed;
    work_item_result.diagnostic = error.what();
    work_item_result.production_outcome = error.production_outcome();
    if(error.package_metadata_failure().has_value()) {
        work_item_result.failure_detail.emplace<PackageMetadataFailure>(
            *error.package_metadata_failure());
        return;
    }
    work_item_result.failure_detail.emplace<
        AurUpdateSourceBuildFailureSnapshot>(
        AurUpdateSourceBuildFailureSnapshot{
            map_source_build_failure_phase(error.phase()),
            error.what(), error.reviewed_source_failure()});
}

void record_transaction_failure(
    AurUpdateWorkItemExecutionResult& work_item_result,
    PackageBaseArtifactInstallTransactionError& error) {
    const AurUpdatePackageTransactionFailureCategory category =
        map_transaction_failure_kind(error.failure_kind());
    const std::optional<int> exit_code = error.exit_code();
    std::vector<PackageBaseArtifactInstallTransactionAttempt> attempts =
        std::move(error).release_attempts();
    AurUpdatePackageTransactionFailureSnapshot failure{
        category, std::move(attempts), exit_code, error.what()};
    work_item_result.status = AurUpdateWorkItemExecutionStatus::Failed;
    work_item_result.failure_kind =
        AurUpdateWorkItemFailureKind::BuildOrInstallFailed;
    work_item_result.transaction_failure = failure;
    work_item_result.production_outcome = error.production_outcome();
    work_item_result.diagnostic = error.what();
    work_item_result.failure_detail.emplace<
        AurUpdatePackageTransactionFailureSnapshot>(
        std::move(failure));
}

void retain_transaction_failure_evidence(
    AurUpdateWorkItemExecutionResult& work_item_result,
    const PackageBaseArtifactInstallTransactionError& error) {
    work_item_result.transaction_failure =
        AurUpdatePackageTransactionFailureSnapshot{
            map_transaction_failure_kind(error.failure_kind()),
            error.attempts(), error.exit_code(), error.what()};
    work_item_result.production_outcome = error.production_outcome();
}

} // namespace

bool AurUpdateSourceBuildExecutionResult::is_success() const noexcept {
    return status == AurUpdateInvocationExecutionStatus::Completed &&
           selected_repository_provider_transaction.is_success();
}

PackageStateChange
AurUpdateSourceBuildExecutionResult::package_state_change()
    const noexcept {
    if(selected_repository_provider_transaction.package_state_change ==
       PackageStateChange::Changed) {
        return PackageStateChange::Changed;
    }
    bool uncertain = selected_repository_provider_transaction.package_state_change == PackageStateChange::Unknown;
    for(const auto& work_item_result : work_item_results) {
        if(work_item_result.transaction_failure) uncertain = true;
        if(work_item_result.devel_execution && work_item_result.devel_execution->operation &&
           *work_item_result.devel_execution->operation != DevelSourceArtifactInstallOperation::NotAttempted) uncertain = true;
        for(const auto& child : work_item_result.child_results) {
            if(child.status == AurUpdateChildExecutionStatus::Installed ||
               child.status == AurUpdateChildExecutionStatus::
                                   InstalledCleanupFailed) {
                return PackageStateChange::Changed;
            }
        }
    }
    return uncertain
               ? PackageStateChange::Unknown
               : PackageStateChange::NoChange;
}

bool AurUpdateSourceBuildExecutionResult::changed_package_state()
    const noexcept {
    return package_state_change() == PackageStateChange::Changed;
}

bool AurUpdateSourceBuildExecutionResult::has_not_attempted_items()
    const noexcept {
    for(const auto& work_item_result : work_item_results) {
        if(work_item_result.status ==
           AurUpdateWorkItemExecutionStatus::NotAttempted) {
            return true;
        }
    }
    return false;
}

bool AurUpdateSourceBuildExecutionResult::has_cleanup_failure()
    const noexcept {
    for(const auto& work_item_result : work_item_results) {
        if(work_item_result.devel_execution &&
           (work_item_result.devel_execution->cleanup == DevelSourceArtifactInstallCleanupState::Failed ||
            work_item_result.devel_execution->build_cleanup_failed ||
            (work_item_result.devel_execution->closure_failure && !work_item_result.devel_execution->closure_failure->cleanup.succeeded()))) return true;
        if(work_item_result.devel_execution && work_item_result.devel_execution->closure_review_failure) {
            const auto* review = &*work_item_result.devel_execution->closure_review_failure;
            if(review && (review->reason == PinnedClosureReviewFailureReason::Cancelled || review->reason == PinnedClosureReviewFailureReason::Declined) &&
               !review->cleanup.succeeded()) return true;
        }
        if(work_item_result.recipe_acquisition_failure && work_item_result.recipe_acquisition_failure->cleanup) return true;
        if(work_item_result.status ==
               AurUpdateWorkItemExecutionStatus::UpdatedCleanupFailed ||
           work_item_result.status == AurUpdateWorkItemExecutionStatus::
                                          NoChangeCleanupFailed) {
            return true;
        }
    }
    return false;
}

std::optional<std::size_t>
AurUpdateSourceBuildExecutionResult::stopped_work_item_index()
    const noexcept {
    for(const auto& work_item_result : work_item_results) {
        if(work_item_result.status == AurUpdateWorkItemExecutionStatus::Cancelled ||
           work_item_result.status == AurUpdateWorkItemExecutionStatus::Failed ||
           work_item_result.status ==
               AurUpdateWorkItemExecutionStatus::UpdatedCleanupFailed ||
           work_item_result.status == AurUpdateWorkItemExecutionStatus::
                                          NoChangeCleanupFailed) {
            return work_item_result.work_item_index;
        }
    }
    return std::nullopt;
}

AurUpdateSourceBuildExecutionResult
execute_prepared_aur_update_source_build_invocation(
    PreparedAurUpdateSourceBuildInvocation invocation,
    const AppConfig& config) {
    // POLICY(#267): capability validity/correlationは最初のexecutor callより前に
    // 全件検証し、moved-from/replayed snapshotをempty successへ潰さない。
    PreparedProductionSourceBuildInvocation& production_invocation =
        invocation.production_invocation_;
    require_valid_prepared_invocation(invocation, production_invocation);
    production_invocation.require_matching_review_policy(config);
    const std::vector<AurUpdatePreparedWorkItemAttribution>& attributions =
        invocation.work_item_attributions();

    AurUpdateSourceBuildExecutionResult result;
    result.work_item_results.reserve(production_invocation.work_items.size());
    for(std::size_t index = 0;
        index < production_invocation.work_items.size(); ++index) {
        result.work_item_results.push_back(make_not_attempted_result(
            production_invocation.work_items[index], attributions[index]));
    }
    // Decisions precede every cache/provider/dependency mutation. Resolve the
    // graph once; keep its original work-item/root indices even when a root
    // declines, and execute only contributions of the remaining roots.
    std::vector<std::size_t> bootstrap_items;
    for(std::size_t index = 0; index < production_invocation.work_items.size(); ++index) {
        if(production_invocation.work_items[index].request.devel_tracking_bootstrap) bootstrap_items.push_back(index);
    }
    std::sort(bootstrap_items.begin(), bootstrap_items.end(), [&](auto left, auto right) {
        return attributions[left].affected_update_plan_indices.front() < attributions[right].affected_update_plan_indices.front();
    });
    const auto cancel_observation = [&](AurUpdateWorkItemExecutionResult& item, const GitObservationCancelled& error) {
        item.status = AurUpdateWorkItemExecutionStatus::Cancelled;
        item.failure_kind = AurUpdateWorkItemFailureKind::None;
        item.observation_cancellation = AurUpdateGitObservationCancellation{error.signal_number(), error.outcome()};
        result.status = AurUpdateInvocationExecutionStatus::StoppedOnWorkItemCancellation;
        return AurUpdateExecutionCancelled(std::move(result));
    };
    std::vector<std::size_t> skipped_roots;
    if(!bootstrap_items.empty()) result.phase = AurUpdateInvocationExecutionPhase::BootstrapDecisions;
    for(const auto index : bootstrap_items) {
        auto& item_result = result.work_item_results[index];
        const auto& trial = *production_invocation.work_items[index].request.devel_tracking_bootstrap;
        AurUpdateBootstrapDecision decision{AurUpdateBootstrapDecisionState::InteractionUnavailable, std::nullopt};
        if(!config.no_confirm && config.user_config.review.diff == ReviewPolicy::Prompt && isatty(STDIN_FILENO) == 1) {
            const auto revalidate = [&] {
                try {
                    return revalidate_devel_tracking_bootstrap(trial);
                } catch(const GitObservationCancelled& error) {
                    if(decision.state == AurUpdateBootstrapDecisionState::Accepted) item_result.bootstrap_decision = decision;
                    throw cancel_observation(item_result, error);
                }
            };
            if(!revalidate()) {
                decision.state = AurUpdateBootstrapDecisionState::ObservationChanged;
            } else {
                auto answer = request_confirmation(localization::format_translated_message(
                                                       "{}: devel tracking baseline is missing. Fully review the source, rebuild and install it to establish {} tracking?",
                                                       trial.package().package_base().package_base(), "Git"),
                                                   ConfirmationDefault::No, false);
                if(const auto* cancelled = std::get_if<ConfirmationCancelled>(&answer)) {
                    item_result.status = AurUpdateWorkItemExecutionStatus::Cancelled;
                    item_result.failure_kind = AurUpdateWorkItemFailureKind::None;
                    item_result.cancellation = *cancelled;
                    result.status = AurUpdateInvocationExecutionStatus::StoppedOnWorkItemCancellation;
                    throw AurUpdateExecutionCancelled(std::move(result));
                }
                if(const auto* accepted = std::get_if<ConfirmationAccepted>(&answer)) {
                    if(accepted->origin != ConfirmationDecisionOrigin::ExplicitToken)
                        throw std::logic_error("Bootstrap requires explicit acceptance.");
                    decision.state = AurUpdateBootstrapDecisionState::Accepted;
                } else if(std::holds_alternative<ConfirmationDeclined>(answer)) {
                    decision.state = AurUpdateBootstrapDecisionState::Declined;
                } else {
                    throw ConfirmationOperationStopped(std::move(answer));
                }
                decision.confirmation = std::move(answer);
                if(decision.state == AurUpdateBootstrapDecisionState::Accepted && !revalidate())
                    decision.state = AurUpdateBootstrapDecisionState::ObservationChanged;
            }
        }
        item_result.bootstrap_decision = std::move(decision);
        if(item_result.bootstrap_decision->state != AurUpdateBootstrapDecisionState::Accepted) {
            for(const auto root : attributions[index].affected_update_plan_indices)
                add_unique(skipped_roots, root);
            item_result.status = AurUpdateWorkItemExecutionStatus::BootstrapSkipped;
            item_result.failure_kind = AurUpdateWorkItemFailureKind::None;
            item_result.bootstrap_skipped_roots = attributions[index].affected_update_plan_indices;
            for(auto& child : item_result.child_results)
                child.status = AurUpdateChildExecutionStatus::BootstrapSkipped;
        }
    }
    std::vector<bool> execute_items(production_invocation.work_items.size(), true);
    PreparedProductionSourceBuildInvocation provider_invocation;
    provider_invocation.database_paths = production_invocation.database_paths;
    for(std::size_t index = 0; index < execute_items.size(); ++index) {
        const auto& roots = attributions[index].affected_update_plan_indices;
        const bool skipped = !roots.empty() && std::all_of(roots.begin(), roots.end(), [&](auto root) {
            return std::find(skipped_roots.begin(), skipped_roots.end(), root) != skipped_roots.end();
        });
        if(skipped) {
            execute_items[index] = false;
            auto& item = result.work_item_results[index];
            item.status = AurUpdateWorkItemExecutionStatus::BootstrapSkipped;
            item.failure_kind = AurUpdateWorkItemFailureKind::None;
            item.bootstrap_skipped_roots = roots;
            for(auto& child : item.child_results)
                child.status = AurUpdateChildExecutionStatus::BootstrapSkipped;
        } else {
            provider_invocation.work_items.push_back(production_invocation.work_items[index]);
            for(const auto& provider : production_invocation.work_items[index].selected_repository_providers)
                add_unique(provider_invocation.selected_repository_providers, provider);
        }
    }
    result.phase = AurUpdateInvocationExecutionPhase::WorkItems;
    if(provider_invocation.work_items.empty()) return result;
    // choice/static preflight完了後、高コストなpackage transactionより先に
    // shared cache capabilityを確定する。
    // The bootstrap answers are already owned by result. Preserve them even
    // when interaction expires before the first source item can be dispatched.
    const auto may_start = [&](AurUpdateInvocationExecutionPhase phase) {
#ifdef MOGUET_ENABLE_AUR_UPDATE_EXECUTION_RUNNER_TEST_HOOKS
        if(g_review_fence_hook) g_review_fence_hook(phase);
#endif
        try {
            production_invocation.require_matching_review_policy(config);
            return true;
        } catch(const std::logic_error& error) {
            result.phase = phase;
            result.status = AurUpdateInvocationExecutionStatus::BlockedByReviewPolicy;
            result.review_policy_diagnostic = error.what();
            if(!provider_invocation.selected_repository_providers.empty()) {
                auto& providers = result.selected_repository_provider_transaction;
                providers.status = SelectedRepositoryProviderTransactionStatus::BlockedBeforeExecution;
                providers.selected_providers = provider_invocation.selected_repository_providers;
                providers.diagnostic = error.what();
            }
            return false;
        }
    };
    if(!may_start(AurUpdateInvocationExecutionPhase::BeforeCacheActivation)) return result;
    provider_invocation.require_matching_patches();
    activate_production_source_build_cache(production_invocation);
    // The filtered invocation shares the retained validated state, including
    // its descriptor identity; a pathname cannot recreate this authority.
    provider_invocation.cache_root = production_invocation.cache_root;
    for(auto& work_item : provider_invocation.work_items)
        work_item.cache_root = production_invocation.cache_root;

    // POLICY(#272): source executionより前にexact provider transactionを
    // invocation全体で1回だけ行う。
    if(!may_start(AurUpdateInvocationExecutionPhase::BeforeProviderTransaction)) return result;
    result.selected_repository_provider_transaction =
        execute_selected_repository_provider_transaction(
            provider_invocation, config);
    if(!result.selected_repository_provider_transaction.is_success()) {
        result.status = AurUpdateInvocationExecutionStatus::
            StoppedOnProviderTransactionFailure;
        return result;
    }

    // POLICY(#267/#268): mutation前に全work item/required child snapshotを
    // owned化済み。成功時だけ次のPackageBaseへ進み、最初のfailureで停止する。
    for(std::size_t index = 0;
        index < production_invocation.work_items.size(); ++index) {
        if(!execute_items[index]) continue;
        AurUpdateWorkItemExecutionResult& work_item_result =
            result.work_item_results[index];
        try {
            auto execution = [&]() -> SourceBuildPackageBaseExecutionResult {
#ifdef MOGUET_ENABLE_AUR_UPDATE_EXECUTION_RUNNER_TEST_HOOKS
                if(!production_invocation.work_items[index].request.devel_tracking_bootstrap && g_non_bootstrap_execution_hook) {
                    if(auto legacy = g_non_bootstrap_execution_hook(production_invocation.work_items[index])) return std::move(*legacy);
                }
#endif
                try {
                    return execute_prepared_package_base_source_build_work_item_typed(
                        production_invocation.work_items[index], production_invocation.database_paths, config);
                } catch(const BootstrapRecipeAcquisitionError& error) {
                    work_item_result.recipe_acquisition_failure = error.failure();
                    if(error.primary()) std::rethrow_exception(error.primary());
                    throw;
                }
            }();
            if(auto* devel = std::get_if<ReviewedDevelExecutionSnapshot>(&execution)) {
                work_item_result.devel_execution.emplace(std::move(*devel));
                const auto& observed = *work_item_result.devel_execution;
                work_item_result.recipe_acquisition_failure = observed.recipe_acquisition_failure;
                work_item_result.production_outcome = observed.production_outcome;
                if(observed.owner && !observed.projection_failed && observed.closure_review_failure) {
                    const auto* review = &*observed.closure_review_failure;
                    if(review && review->reason == PinnedClosureReviewFailureReason::Cancelled && review->cancellation) {
                        // Reuse the formal stop handler below, retaining the
                        // live owner, prior R facts and original cleanup detail.
                        throw ConfirmationOperationStopped(ConfirmationCancelled{*review->cancellation});
                    }
                    if(review && review->reason == PinnedClosureReviewFailureReason::Declined && observed.required_review_decline &&
                       observed.required_review_decline->reason() == ReviewedSourceOperationStopReason::NonExplicitAcceptance) {
                        // Same required-acceptance disposition as a declined
                        // bootstrap recipe review; no compatibility fallback.
                        ReviewedSourceProductionFailure declined{
                            ReviewedSourceProductionFailureStage::Acceptance,
                            ReviewedSourceProductionFailureReason::ReviewOperationStopped,
                            *observed.required_review_decline};
                        work_item_result.status = AurUpdateWorkItemExecutionStatus::Failed;
                        work_item_result.failure_kind = AurUpdateWorkItemFailureKind::BuildOrInstallFailed;
                        work_item_result.diagnostic = localization::translate_message(
                            "The required confirmation was declined. Any earlier completed phases remain unchanged.");
                        work_item_result.failure_detail = AurUpdateSourceBuildFailureSnapshot{
                            AurUpdateSourceBuildFailureCategory::Other, *work_item_result.diagnostic, std::move(declined)};
                        result.status = AurUpdateInvocationExecutionStatus::StoppedOnWorkItemFailure;
                        return result;
                    }
                }
                work_item_result.status = observed.complete ? AurUpdateWorkItemExecutionStatus::Updated : AurUpdateWorkItemExecutionStatus::Failed;
                work_item_result.failure_kind = observed.complete ? AurUpdateWorkItemFailureKind::None : AurUpdateWorkItemFailureKind::AuthoritativeExecutionIncomplete;
                for(const auto& artifact : observed.selected_artifacts) {
                    const auto child = std::find_if(work_item_result.child_results.begin(), work_item_result.child_results.end(),
                                                    [&](const auto& value) { return value.required_package_name == artifact.package_name; });
                    if(child == work_item_result.child_results.end() || child->selected_artifact ||
                       observed.operation != DevelSourceArtifactInstallOperation::Succeeded)
                        throw std::logic_error("Authoritative execution child correlation failed.");
                    child->selected_artifact = artifact;
                    child->status = AurUpdateChildExecutionStatus::Installed;
                }
                // Compatibility snapshots in pure runner tests retain a single
                // artifact; production fills the exact selected vector above.
                if(observed.selected_artifacts.empty() && observed.artifact) {
                    if(work_item_result.child_results.size() != 1 ||
                       observed.artifact->package_name != work_item_result.child_results.front().required_package_name)
                        throw std::logic_error("Authoritative execution child correlation failed.");
                    work_item_result.child_results.front().selected_artifact = observed.artifact;
                    work_item_result.child_results.front().status = AurUpdateChildExecutionStatus::Installed;
                }
                work_item_result.unselected_artifacts = observed.unselected_artifacts;
                if(!observed.complete) {
                    if(observed.version_guard_failure) {
                        work_item_result.failure_kind = AurUpdateWorkItemFailureKind::BuildOrInstallFailed;
                        work_item_result.failure_detail = *observed.version_guard_failure;
                        work_item_result.diagnostic = observed.version_guard_diagnostic.value_or("Automatic AUR Version update refused before package transaction.");
                    } else
                        work_item_result.diagnostic = "Authoritative devel execution incomplete; installation/publication details retained.";
                    result.status = AurUpdateInvocationExecutionStatus::StoppedOnWorkItemFailure;
                    return result;
                }
                continue;
            }
            if(production_invocation.work_items[index].request.devel_tracking_bootstrap) {
                throw std::logic_error("Bootstrap execution did not return authoritative devel provenance.");
            }
            auto completed = std::get<PackageBaseSourceBuildExecutionResult>(std::move(execution));
            work_item_result.production_outcome =
                completed.production_outcome();
            if(auto failure = validate_completed_package_base_result(
                   completed, work_item_result)) {
                record_correlation_failure(
                    work_item_result, std::move(*failure));
                result.status = AurUpdateInvocationExecutionStatus::
                    StoppedOnWorkItemFailure;
                return result;
            }
            promote_completed_result(
                work_item_result, std::move(completed), false);
        } catch(SeparatedPackageBaseSourceBuildCleanupError& error) {
            work_item_result.production_outcome =
                error.result().production_outcome();
            if(auto failure = validate_completed_package_base_result(
                   error.result(), work_item_result)) {
                record_correlation_failure(
                    work_item_result, std::move(*failure));
                result.status = AurUpdateInvocationExecutionStatus::
                    StoppedOnWorkItemFailure;
                return result;
            }
            work_item_result.diagnostic = error.what();
            promote_completed_result(
                work_item_result,
                std::move(error).release_result(), true);
            result.status = AurUpdateInvocationExecutionStatus::
                StoppedAfterPackageCleanupFailure;
            return result;
        } catch(const SeparatedPackageBaseSourceBuildPreparationError& error) {
            if(auto failure = validate_preparation_failure(
                   error, work_item_result)) {
                record_correlation_failure(
                    work_item_result, std::move(*failure));
            } else {
                record_preparation_failure(work_item_result, error);
            }
            result.status = AurUpdateInvocationExecutionStatus::
                StoppedOnWorkItemFailure;
            return result;
        } catch(SeparatedPackageBaseSourceBuildPhaseError& error) {
            record_phase_failure(work_item_result, error);
            result.status = AurUpdateInvocationExecutionStatus::
                StoppedOnWorkItemFailure;
            return result;
        } catch(PackageBaseArtifactInstallTransactionError& error) {
            if(auto failure = validate_package_transaction_failure(
                   error, work_item_result)) {
                retain_transaction_failure_evidence(
                    work_item_result, error);
                record_correlation_failure(
                    work_item_result, std::move(*failure));
            } else {
                record_transaction_failure(work_item_result, error);
            }
            result.status = AurUpdateInvocationExecutionStatus::
                StoppedOnWorkItemFailure;
            return result;
        } catch(const BootstrapRecipeAcquisitionError& error) {
            work_item_result.recipe_acquisition_failure = error.failure();
            if(error.failure().reason == RecipeAcquisitionFailureReason::Cancelled) {
                work_item_result.status = AurUpdateWorkItemExecutionStatus::Cancelled;
                work_item_result.failure_kind = AurUpdateWorkItemFailureKind::None;
                result.status = AurUpdateInvocationExecutionStatus::StoppedOnWorkItemCancellation;
                throw AurUpdateExecutionCancelled(std::move(result));
            }
            work_item_result.status = AurUpdateWorkItemExecutionStatus::Failed;
            work_item_result.failure_kind = AurUpdateWorkItemFailureKind::BuildOrInstallFailed;
            work_item_result.failure_detail = AurUpdateSourceBuildFailureSnapshot{
                AurUpdateSourceBuildFailureCategory::Other, error.what(), std::nullopt};
            work_item_result.diagnostic = error.what();
            result.status = AurUpdateInvocationExecutionStatus::StoppedOnWorkItemFailure;
            return result;
        } catch(const ReviewedSourceProductionError& error) {
            // A review stop accompanied by acquisition cleanup failure bypasses
            // the generic source-build wrapper; retain its original typed cause.
            work_item_result.status = AurUpdateWorkItemExecutionStatus::Failed;
            work_item_result.failure_kind = AurUpdateWorkItemFailureKind::BuildOrInstallFailed;
            work_item_result.failure_detail = AurUpdateSourceBuildFailureSnapshot{
                AurUpdateSourceBuildFailureCategory::Other, error.what(), error.failure()};
            work_item_result.diagnostic = error.what();
            result.status = AurUpdateInvocationExecutionStatus::StoppedOnWorkItemFailure;
            return result;
        } catch(const PackageMetadataError& error) {
            work_item_result.status = AurUpdateWorkItemExecutionStatus::Failed;
            work_item_result.failure_kind =
                AurUpdateWorkItemFailureKind::BuildOrInstallFailed;
            work_item_result.failure_detail.emplace<PackageMetadataFailure>(
                error.failure());
            work_item_result.diagnostic = error.what();
            result.status = AurUpdateInvocationExecutionStatus::
                StoppedOnWorkItemFailure;
            return result;
        } catch(const TrustedCacheError& error) {
            if(work_item_result.recipe_acquisition_failure) {
                // Retain both the unsafe review workspace and its failed
                // cleanup instead of losing the accepted item's partial facts.
                work_item_result.status = AurUpdateWorkItemExecutionStatus::Failed;
                work_item_result.failure_kind = AurUpdateWorkItemFailureKind::BuildOrInstallFailed;
                work_item_result.failure_detail = error.failure();
                work_item_result.diagnostic = error.what();
                result.status = AurUpdateInvocationExecutionStatus::StoppedOnWorkItemFailure;
                return result;
            }
            // Aggregate ownerがcache authorityのtyped payloadを転写できるよう、
            // ordinary work-item failureへcontainせずrethrowする。
            throw;
        } catch(const GitObservationCancelled& error) {
            throw cancel_observation(work_item_result, error);
        } catch(const ConfirmationOperationStopped& stop) {
            const auto* cancellation = std::get_if<ConfirmationCancelled>(&stop.result());
            if(cancellation == nullptr) throw;
            work_item_result.status = AurUpdateWorkItemExecutionStatus::Cancelled;
            work_item_result.failure_kind = AurUpdateWorkItemFailureKind::None;
            work_item_result.cancellation = *cancellation;
            result.status = AurUpdateInvocationExecutionStatus::StoppedOnWorkItemCancellation;
            // Preserve the completed prefix and untouched suffix without turning
            // operation cancellation into an ordinary executor return.
            throw AurUpdateExecutionCancelled(std::move(result));
        } catch(const RecipePatchSaveError& error) {
            work_item_result.status = AurUpdateWorkItemExecutionStatus::Failed;
            work_item_result.failure_kind = AurUpdateWorkItemFailureKind::BuildOrInstallFailed;
            work_item_result.failure_detail = AurUpdateSourceBuildFailureSnapshot{
                AurUpdateSourceBuildFailureCategory::PatchCustomizationSave, error.what(), std::nullopt, std::current_exception()};
            work_item_result.diagnostic = error.what();
            result.status = AurUpdateInvocationExecutionStatus::StoppedOnWorkItemFailure;
            return result;
        } catch(const std::exception& error) {
            work_item_result.status = AurUpdateWorkItemExecutionStatus::Failed;
            work_item_result.failure_kind =
                AurUpdateWorkItemFailureKind::BuildOrInstallFailed;
            work_item_result.failure_detail.emplace<
                AurUpdateSourceBuildFailureSnapshot>(
                AurUpdateSourceBuildFailureSnapshot{
                    AurUpdateSourceBuildFailureCategory::Other,
                    error.what(), std::nullopt});
            work_item_result.diagnostic = error.what();
            result.status = AurUpdateInvocationExecutionStatus::
                StoppedOnWorkItemFailure;
            return result;
        } catch(...) {
            work_item_result.status = AurUpdateWorkItemExecutionStatus::Failed;
            work_item_result.failure_kind =
                AurUpdateWorkItemFailureKind::UnknownException;
            work_item_result.failure_detail = std::monostate{};
            work_item_result.diagnostic = unknown_exception_diagnostic();
            result.status = AurUpdateInvocationExecutionStatus::
                StoppedOnWorkItemFailure;
            return result;
        }
    }

    return result;
}

AurUpdateExecutionCancelled::AurUpdateExecutionCancelled(AurUpdateSourceBuildExecutionResult result) noexcept
    : result_(std::move(result)) {
}

const AurUpdateSourceBuildExecutionResult& AurUpdateExecutionCancelled::result() const noexcept {
    return result_;
}

AurUpdateSourceBuildExecutionResult AurUpdateExecutionCancelled::release_result() && noexcept {
    return std::move(result_);
}

const char* AurUpdateExecutionCancelled::what() const noexcept {
    return "AUR update cancelled; partial execution results retained.";
}

#ifdef MOGUET_ENABLE_AUR_UPDATE_EXECUTION_RUNNER_TEST_HOOKS
void set_aur_update_review_fence_test_hook(AurUpdateReviewFenceTestHook hook) {
    g_review_fence_hook = std::move(hook);
}

void set_aur_update_non_bootstrap_execution_test_hook(AurUpdateNonBootstrapExecutionTestHook hook) {
    g_non_bootstrap_execution_hook = std::move(hook);
}
#endif
