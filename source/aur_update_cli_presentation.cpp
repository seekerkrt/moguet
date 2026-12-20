#include "aur_update_cli_presentation.hpp"

#include "aur_update_operation_result.hpp"
#include "application_identity.hpp"
#include "cross_source_version_lock_observation.hpp"
#include "localization.hpp"
#include "terminal_safe_text.hpp"
#include "reviewed_source_production_failure.hpp"
#include "reviewed_source_production_outcome.hpp"

#include <algorithm>
#include <iterator>
#include <set>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>

namespace {

bool is_known_install_reason(DesiredInstallReason reason) noexcept {
    return reason == DesiredInstallReason::Explicit ||
           reason == DesiredInstallReason::Dependency;
}

std::string install_reason_label(DesiredInstallReason reason) {
    switch(reason) {
        case DesiredInstallReason::Explicit:
            return localization::translate_message("explicit");
        case DesiredInstallReason::Dependency:
            return localization::translate_message("dependency");
    }
    throw std::logic_error(localization::format_translated_message(
        // TRANSLATORS: AUR is a runtime project identity.
        "Unknown {} child desired install reason.", "AUR"));
}

std::string metadata_error_label(PackageMetadataErrorCode code) {
    switch(code) {
        case PackageMetadataErrorCode::ConfigurationUnavailable:
            return localization::translate_message("configuration unavailable");
        case PackageMetadataErrorCode::ConfigurationMalformed:
            return localization::translate_message("configuration malformed");
        case PackageMetadataErrorCode::InitializationFailed:
            return localization::translate_message(
                "database initialization failed");
        case PackageMetadataErrorCode::LocalDatabaseUnavailable:
            return localization::translate_message(
                "local database unavailable");
        case PackageMetadataErrorCode::InvalidPackageName:
            return localization::translate_message("invalid package name");
        case PackageMetadataErrorCode::QueryFailed:
            return localization::translate_message("package query failed");
        case PackageMetadataErrorCode::MalformedMetadata:
            return localization::translate_message(
                "malformed package metadata");
        case PackageMetadataErrorCode::SyncDatabaseUnavailable:
            return localization::translate_message(
                "sync database unavailable");
        case PackageMetadataErrorCode::RepositoryNotConfigured:
            return localization::translate_message(
                "repository not configured");
    }
    throw std::logic_error(localization::translate_message(
        "Unknown package metadata failure code."));
}

std::string source_build_failure_summary(
    const AurUpdateSourceBuildFailureSnapshot& failure) {
    if(failure.reviewed_source_failure.has_value()) {
        return reviewed_source_production_failure_diagnostic(
            *failure.reviewed_source_failure);
    }
    switch(failure.category) {
        case AurUpdateSourceBuildFailureCategory::Build:
            return localization::translate_message("source build failure");
        case AurUpdateSourceBuildFailureCategory::ArtifactValidation:
            return localization::translate_message(
                "artifact validation failure");
        case AurUpdateSourceBuildFailureCategory::ArtifactIdentity:
            return localization::translate_message("artifact identity failure");
        case AurUpdateSourceBuildFailureCategory::InstallPreparation:
            return localization::translate_message(
                "install preparation failure");
        case AurUpdateSourceBuildFailureCategory::InstallTransaction:
            return localization::translate_message(
                "install transaction failure");
        case AurUpdateSourceBuildFailureCategory::PatchCustomizationSave:
            // Save failure diagnostics carry the two commit-point facts. The
            // Normal summary must not hide retained material behind a generic
            // build/install label; the typed exception remains in the snapshot.
            return failure.diagnostic;
        case AurUpdateSourceBuildFailureCategory::Other:
            return localization::translate_message("build or install failure");
    }
    throw std::logic_error(localization::format_translated_message(
        // TRANSLATORS: AUR is a runtime project identity.
        "Unknown {} source-build failure category.", "AUR"));
}

std::string correlation_failure_label(
    AurUpdateExecutionCorrelationFailureReason reason) {
    switch(reason) {
        case AurUpdateExecutionCorrelationFailureReason::PackageBaseMismatch:
            return localization::format_translated_message(
                // TRANSLATORS: PackageBase is a runtime Arch metadata-key identity.
                "{} mismatch", "PackageBase");
        case AurUpdateExecutionCorrelationFailureReason::DesiredInstallReasonMismatch:
            return localization::translate_message("install reason mismatch");
        case AurUpdateExecutionCorrelationFailureReason::
            SelectedArtifactIdentityMismatch:
            return localization::translate_message(
                "selected artifact identity mismatch");
        case AurUpdateExecutionCorrelationFailureReason::EmptySelectedArtifactVersion:
            return localization::translate_message(
                "selected artifact version missing");
        case AurUpdateExecutionCorrelationFailureReason::UnknownChildOutcome:
            return localization::translate_message("unknown child outcome");
        case AurUpdateExecutionCorrelationFailureReason::DuplicateSelectedChild:
            return localization::translate_message("duplicate selected child");
        case AurUpdateExecutionCorrelationFailureReason::MissingSelectedChild:
            return localization::translate_message("missing selected child");
        case AurUpdateExecutionCorrelationFailureReason::ExtraSelectedChild:
            return localization::translate_message("extra selected child");
        case AurUpdateExecutionCorrelationFailureReason::
            InvalidUnselectedArtifactIdentity:
            return localization::translate_message(
                "invalid unselected artifact identity");
        case AurUpdateExecutionCorrelationFailureReason::
            SelectedAndUnselectedIdentityOverlap:
            return localization::translate_message(
                "selected/unselected identity overlap");
        case AurUpdateExecutionCorrelationFailureReason::
            DuplicateUnselectedArtifactIdentity:
            return localization::translate_message(
                "duplicate unselected artifact identity");
    }
    throw std::logic_error(localization::format_translated_message(
        // TRANSLATORS: AUR is a runtime project identity.
        "Unknown {} execution correlation failure reason.", "AUR"));
}

std::string transaction_failure_summary(
    const AurUpdatePackageTransactionFailureSnapshot& failure) {
    switch(failure.category) {
        case AurUpdatePackageTransactionFailureCategory::CommandFailed: {
            if(failure.exit_code.has_value()) {
                return localization::format_translated_message(
                    // TRANSLATORS: The placeholder is an external process exit code.
                    "package transaction failed (exit code {})",
                    *failure.exit_code);
            }
            return localization::translate_message(
                "package transaction failed");
        }
        case AurUpdatePackageTransactionFailureCategory::CommandExecutionFailed:
            if(failure.exit_code.has_value()) {
                throw std::logic_error(localization::format_translated_message(
                    // TRANSLATORS: AUR is a runtime project identity.
                    "{} transaction process failure unexpectedly has an exit code.",
                    "AUR"));
            }
            return localization::translate_message(
                       "package transaction process exception") +
                   " " +
                   localization::format_translated_message("Check the actual installed package state and {} log before retrying.", "pacman");
        case AurUpdatePackageTransactionFailureCategory::Other:
            if(failure.exit_code.has_value()) {
                throw std::logic_error(localization::format_translated_message(
                    // TRANSLATORS: AUR is a runtime project identity.
                    "{} unknown transaction failure unexpectedly has an exit code.",
                    "AUR"));
            }
            return localization::translate_message(
                       "package transaction unknown exception") +
                   " " +
                   localization::format_translated_message("Check the actual installed package state and {} log before retrying.", "pacman");
    }
    throw std::logic_error(localization::format_translated_message(
        // TRANSLATORS: AUR is a runtime project identity.
        "Unknown {} package transaction failure category.", "AUR"));
}

std::string failure_detail_summary(
    AurUpdateWorkItemFailureKind kind,
    const AurUpdateWorkItemFailureDetail* detail) {
    const bool has_typed_detail = detail != nullptr &&
                                  !std::holds_alternative<std::monostate>(*detail);
    switch(kind) {
        case AurUpdateWorkItemFailureKind::None:
            if(has_typed_detail) {
                throw std::logic_error(localization::format_translated_message(
                    // TRANSLATORS: AUR is a runtime project identity.
                    "Successful {} work item unexpectedly has failure detail.",
                    "AUR"));
            }
            return localization::translate_message("none");
        case AurUpdateWorkItemFailureKind::CleanupFailedAfterPackageTransaction:
            if(has_typed_detail) {
                throw std::logic_error(localization::format_translated_message(
                    // TRANSLATORS: AUR is a runtime project identity.
                    "{} cleanup failure has unexpected typed failure detail.",
                    "AUR"));
            }
            return localization::translate_message(
                "cleanup failure after successful package transaction");
        case AurUpdateWorkItemFailureKind::UnknownException:
            if(has_typed_detail) {
                throw std::logic_error(localization::format_translated_message(
                    // TRANSLATORS: AUR is a runtime project identity.
                    "Unknown {} failure has unexpected typed failure detail.",
                    "AUR"));
            }
            return localization::translate_message("unknown exception");
        case AurUpdateWorkItemFailureKind::PriorWorkItemStopped:
            if(has_typed_detail) {
                throw std::logic_error(localization::format_translated_message(
                    // TRANSLATORS: NotAttempted is a runtime enum token; AUR is a runtime project identity.
                    "{} {} work item has unexpected failure detail.",
                    "NotAttempted", "AUR"));
            }
            return localization::translate_message("prior work item stopped");
        case AurUpdateWorkItemFailureKind::AuthoritativeExecutionIncomplete:
            return localization::translate_message("authoritative execution incomplete; installation and publication outcomes are retained separately");
        case AurUpdateWorkItemFailureKind::BuildOrInstallFailed:
            break;
        default:
            throw std::logic_error(localization::format_translated_message(
                // TRANSLATORS: AUR is a runtime project identity.
                "Unknown {} work-item failure kind.", "AUR"));
    }

    if(detail == nullptr) {
        return localization::translate_message("build or install failure");
    }
    return std::visit(
        [](const auto& failure) -> std::string {
            using Failure = std::decay_t<decltype(failure)>;
            if constexpr(std::is_same_v<Failure, std::monostate> || std::is_same_v<Failure, TrustedCacheFailure>) {
                return localization::translate_message(
                    "build or install failure");
            } else if constexpr(std::is_same_v<
                                    Failure,
                                    PackageBaseArtifactIdentitySelectionFailure>) {
                return localization::translate_message(
                    "artifact selection failure");
            } else if constexpr(std::is_same_v<
                                    Failure,
                                    MixedPackageBaseInstallReasonUnsupported>) {
                return localization::translate_message(
                    "mixed install reason unsupported");
            } else if constexpr(std::is_same_v<Failure, AutomaticAurVersionGuardFailure>) {
                // The shared formatter uses only retained typed facts. It
                // never re-compares versions or reconstructs install authority.
                return automatic_aur_version_guard_diagnostic(failure);
            } else if constexpr(std::is_same_v<Failure, PackageMetadataFailure>) {
                return localization::translate_message(
                           "package metadata failure") +
                       " (" + metadata_error_label(failure.code) + ")";
            } else if constexpr(std::is_same_v<
                                    Failure,
                                    AurUpdateSourceBuildFailureSnapshot>) {
                return source_build_failure_summary(failure);
            } else if constexpr(std::is_same_v<
                                    Failure,
                                    AurUpdatePackageTransactionFailureSnapshot>) {
                return transaction_failure_summary(failure);
            } else if constexpr(std::is_same_v<
                                    Failure,
                                    AurUpdateExecutionCorrelationFailure>) {
                return localization::translate_message(
                           "result correlation failure") +
                       " (" + correlation_failure_label(failure.reason) +
                       ")";
            }
        },
        *detail);
}

bool is_known_work_item_status(
    AurUpdateWorkItemExecutionStatus status) noexcept {
    switch(status) {
        case AurUpdateWorkItemExecutionStatus::BootstrapSkipped:
        case AurUpdateWorkItemExecutionStatus::Updated:
        case AurUpdateWorkItemExecutionStatus::NoChange:
        case AurUpdateWorkItemExecutionStatus::Cancelled:
        case AurUpdateWorkItemExecutionStatus::Failed:
        case AurUpdateWorkItemExecutionStatus::UpdatedCleanupFailed:
        case AurUpdateWorkItemExecutionStatus::NoChangeCleanupFailed:
        case AurUpdateWorkItemExecutionStatus::NotAttempted:
            return true;
    }
    return false;
}

bool is_known_child_status(AurUpdateChildExecutionStatus status) noexcept {
    switch(status) {
        case AurUpdateChildExecutionStatus::BootstrapSkipped:
        case AurUpdateChildExecutionStatus::Installed:
        case AurUpdateChildExecutionStatus::SkippedAsNeeded:
        case AurUpdateChildExecutionStatus::InstalledCleanupFailed:
        case AurUpdateChildExecutionStatus::SkippedAsNeededCleanupFailed:
        case AurUpdateChildExecutionStatus::NotAttempted:
            return true;
    }
    return false;
}

bool is_selected_child_status(AurUpdateChildExecutionStatus status) noexcept {
    return status == AurUpdateChildExecutionStatus::Installed ||
           status == AurUpdateChildExecutionStatus::SkippedAsNeeded ||
           status == AurUpdateChildExecutionStatus::InstalledCleanupFailed ||
           status ==
               AurUpdateChildExecutionStatus::SkippedAsNeededCleanupFailed;
}

bool child_status_matches_work_item(
    AurUpdateWorkItemExecutionStatus work_item_status,
    AurUpdateChildExecutionStatus child_status) noexcept {
    switch(work_item_status) {
        case AurUpdateWorkItemExecutionStatus::BootstrapSkipped:
            return child_status == AurUpdateChildExecutionStatus::BootstrapSkipped;
        case AurUpdateWorkItemExecutionStatus::Updated:
            return child_status == AurUpdateChildExecutionStatus::Installed ||
                   child_status == AurUpdateChildExecutionStatus::SkippedAsNeeded;
        case AurUpdateWorkItemExecutionStatus::NoChange:
            return child_status == AurUpdateChildExecutionStatus::SkippedAsNeeded;
        case AurUpdateWorkItemExecutionStatus::Cancelled:
        case AurUpdateWorkItemExecutionStatus::Failed:
        case AurUpdateWorkItemExecutionStatus::NotAttempted:
            return child_status == AurUpdateChildExecutionStatus::NotAttempted;
        case AurUpdateWorkItemExecutionStatus::UpdatedCleanupFailed:
            return child_status ==
                       AurUpdateChildExecutionStatus::InstalledCleanupFailed ||
                   child_status == AurUpdateChildExecutionStatus::
                                       SkippedAsNeededCleanupFailed;
        case AurUpdateWorkItemExecutionStatus::NoChangeCleanupFailed:
            return child_status == AurUpdateChildExecutionStatus::
                                       SkippedAsNeededCleanupFailed;
    }
    return false;
}

bool failure_kind_matches_work_item(
    AurUpdateWorkItemExecutionStatus status,
    AurUpdateWorkItemFailureKind kind) noexcept {
    switch(status) {
        case AurUpdateWorkItemExecutionStatus::BootstrapSkipped:
        case AurUpdateWorkItemExecutionStatus::Updated:
        case AurUpdateWorkItemExecutionStatus::NoChange:
            return kind == AurUpdateWorkItemFailureKind::None;
        case AurUpdateWorkItemExecutionStatus::Cancelled:
            return kind == AurUpdateWorkItemFailureKind::None;
        case AurUpdateWorkItemExecutionStatus::Failed:
            return kind == AurUpdateWorkItemFailureKind::AuthoritativeExecutionIncomplete || kind == AurUpdateWorkItemFailureKind::BuildOrInstallFailed ||
                   kind == AurUpdateWorkItemFailureKind::UnknownException;
        case AurUpdateWorkItemExecutionStatus::UpdatedCleanupFailed:
        case AurUpdateWorkItemExecutionStatus::NoChangeCleanupFailed:
            return kind == AurUpdateWorkItemFailureKind::
                               CleanupFailedAfterPackageTransaction;
        case AurUpdateWorkItemExecutionStatus::NotAttempted:
            return kind == AurUpdateWorkItemFailureKind::PriorWorkItemStopped;
    }
    return false;
}

void require_valid_identity(
    const ArtifactPackageIdentity& identity,
    std::string diagnostic) {
    if(identity.package_name.empty() || identity.full_version.empty()) {
        throw std::logic_error(std::move(diagnostic));
    }
}

bool transaction_snapshots_match(
    const AurUpdatePackageTransactionFailureSnapshot& left,
    const AurUpdatePackageTransactionFailureSnapshot& right) noexcept {
    if(left.category != right.category || left.exit_code != right.exit_code ||
       left.attempted_artifacts.size() != right.attempted_artifacts.size()) {
        return false;
    }
    for(std::size_t index = 0; index < left.attempted_artifacts.size();
        ++index) {
        const AurUpdatePackageTransactionAttempt& left_attempt =
            left.attempted_artifacts[index];
        const AurUpdatePackageTransactionAttempt& right_attempt =
            right.attempted_artifacts[index];
        if(left_attempt.identity.package_name !=
               right_attempt.identity.package_name ||
           left_attempt.identity.full_version !=
               right_attempt.identity.full_version ||
           left_attempt.desired_reason != right_attempt.desired_reason) {
            return false;
        }
    }
    return true;
}

void require_coherent_work_item(
    const AurUpdateWorkItemExecutionResult& work_item) {
    if(!is_known_work_item_status(work_item.status)) {
        throw std::logic_error(localization::format_translated_message(
            // TRANSLATORS: AUR is a runtime project identity.
            "Unknown {} work-item execution status.", "AUR"));
    }
    const bool cancelled = work_item.status == AurUpdateWorkItemExecutionStatus::Cancelled;
    if(!has_consistent_cancellation_origin(work_item) ||
       (cancelled && (work_item.production_outcome || work_item.devel_execution || work_item.diagnostic) &&
        !has_consistent_closure_review_cancellation(work_item)) ||
       work_item.package_base.empty() || work_item.child_results.empty() ||
       work_item.child_results.size() != work_item.plan_package_names.size() ||
       !failure_kind_matches_work_item(work_item.status, work_item.failure_kind)) {
        throw std::logic_error(localization::format_translated_message(
            // TRANSLATORS: AUR is a runtime project identity.
            "{} work-item presentation snapshot is incoherent.", "AUR"));
    }
    if(work_item.child_results.size() == 1) {
        if(work_item.package_name !=
           work_item.child_results.front().required_package_name) {
            throw std::logic_error(localization::format_translated_message(
                // TRANSLATORS: AUR is a runtime project identity.
                "{} singular work-item package identity is incoherent.",
                "AUR"));
        }
    } else if(!work_item.package_name.empty()) {
        throw std::logic_error(localization::format_translated_message(
            // TRANSLATORS: AUR is a runtime project identity.
            "{} multiple-child work item retained a singular package name.",
            "AUR"));
    }

    std::set<std::string> selected_names;
    bool has_installed_child = false;
    for(std::size_t index = 0; index < work_item.child_results.size(); ++index) {
        const AurUpdateChildExecutionResult& child =
            work_item.child_results[index];
        if(!is_known_child_status(child.status)) {
            throw std::logic_error(localization::format_translated_message(
                // TRANSLATORS: AUR is a runtime project identity.
                "Unknown {} child execution status.", "AUR"));
        }
        if(child.work_item_index != work_item.work_item_index ||
           child.build_plan_order_index != work_item.build_plan_order_index ||
           child.required_child_index != index ||
           child.package_base != work_item.package_base ||
           child.required_package_name.empty() ||
           child.required_package_name != work_item.plan_package_names[index] ||
           !is_known_install_reason(child.desired_install_reason) ||
           (!child_status_matches_work_item(work_item.status, child.status) &&
            !(work_item.devel_execution && work_item.status == AurUpdateWorkItemExecutionStatus::Failed &&
              work_item.devel_execution->operation == DevelSourceArtifactInstallOperation::Succeeded &&
              work_item.devel_execution->receipt == DevelSourceArtifactInstallReceipt::Complete &&
              child.status == AurUpdateChildExecutionStatus::Installed))) {
            throw std::logic_error(localization::format_translated_message(
                // TRANSLATORS: AUR is a runtime project identity.
                "{} child presentation snapshot is incoherent.", "AUR"));
        }

        if(is_selected_child_status(child.status)) {
            if(!child.selected_artifact.has_value()) {
                throw std::logic_error(localization::format_translated_message(
                    // TRANSLATORS: AUR is a runtime project identity.
                    "Completed {} child has no selected artifact identity.",
                    "AUR"));
            }
            require_valid_identity(
                *child.selected_artifact,
                localization::format_translated_message(
                    // TRANSLATORS: AUR is a runtime project identity.
                    "Selected {} artifact has an incomplete package identity.",
                    "AUR"));
            if(child.selected_artifact->package_name !=
                   child.required_package_name ||
               !selected_names.insert(
                                  child.selected_artifact->package_name)
                    .second) {
                throw std::logic_error(localization::format_translated_message(
                    // TRANSLATORS: AUR is a runtime project identity.
                    "Selected {} child artifact identity is incoherent.",
                    "AUR"));
            }
        } else if(child.selected_artifact.has_value()) {
            throw std::logic_error(localization::format_translated_message(
                // TRANSLATORS: AUR is a runtime project identity.
                "Uncompleted {} child unexpectedly has a selected artifact.",
                "AUR"));
        }
        has_installed_child = has_installed_child ||
                              child.status == AurUpdateChildExecutionStatus::Installed ||
                              child.status ==
                                  AurUpdateChildExecutionStatus::InstalledCleanupFailed;
    }

    if((work_item.status == AurUpdateWorkItemExecutionStatus::Updated ||
        work_item.status ==
            AurUpdateWorkItemExecutionStatus::UpdatedCleanupFailed) &&
       !has_installed_child) {
        throw std::logic_error(localization::format_translated_message(
            // TRANSLATORS: AUR is a runtime project identity.
            "Updated {} work item has no installed child outcome.", "AUR"));
    }

    std::set<std::string> unselected_names;
    for(const ArtifactPackageIdentity& identity :
        work_item.unselected_artifacts) {
        require_valid_identity(
            identity, localization::format_translated_message(
                          // TRANSLATORS: AUR is a runtime project identity.
                          "Unselected {} artifact has an incomplete package identity.",
                          "AUR"));
        if(selected_names.contains(identity.package_name) ||
           !unselected_names.insert(identity.package_name).second) {
            throw std::logic_error(localization::format_translated_message(
                // TRANSLATORS: AUR is a runtime project identity.
                "Unselected {} artifact identity is incoherent.", "AUR"));
        }
    }
    if((work_item.status == AurUpdateWorkItemExecutionStatus::Cancelled ||
        work_item.status == AurUpdateWorkItemExecutionStatus::Failed ||
        work_item.status == AurUpdateWorkItemExecutionStatus::NotAttempted) &&
       !work_item.unselected_artifacts.empty() && !work_item.devel_execution) {
        throw std::logic_error(localization::format_translated_message(
            // TRANSLATORS: AUR is a runtime project identity.
            "Uncompleted {} work item retained unselected artifacts.",
            "AUR"));
    }

    const auto* transaction_detail = std::get_if<
        AurUpdatePackageTransactionFailureSnapshot>(
        &work_item.failure_detail);
    if(work_item.transaction_failure.has_value()) {
        if(work_item.status != AurUpdateWorkItemExecutionStatus::Failed) {
            throw std::logic_error(localization::format_translated_message(
                // TRANSLATORS: AUR is a runtime project identity.
                "Non-failed {} work item retained transaction failure evidence.",
                "AUR"));
        }
        static_cast<void>(transaction_failure_summary(
            *work_item.transaction_failure));
        for(const AurUpdatePackageTransactionAttempt& attempt :
            work_item.transaction_failure->attempted_artifacts) {
            require_valid_identity(
                attempt.identity,
                localization::format_translated_message(
                    // TRANSLATORS: AUR is a runtime project identity.
                    "{} transaction attempt has an incomplete package identity.",
                    "AUR"));
            static_cast<void>(install_reason_label(attempt.desired_reason));
        }
        if(transaction_detail != nullptr) {
            if(!transaction_snapshots_match(
                   *transaction_detail, *work_item.transaction_failure)) {
                throw std::logic_error(localization::format_translated_message(
                    // TRANSLATORS: AUR is a runtime project identity.
                    "{} transaction failure snapshots are inconsistent.",
                    "AUR"));
            }
        } else if(!std::holds_alternative<
                      AurUpdateExecutionCorrelationFailure>(
                      work_item.failure_detail)) {
            throw std::logic_error(localization::format_translated_message(
                // TRANSLATORS: AUR is a runtime project identity.
                "{} transaction evidence has no typed transaction or correlation failure.",
                "AUR"));
        }
    } else if(transaction_detail != nullptr) {
        throw std::logic_error(localization::format_translated_message(
            // TRANSLATORS: AUR is a runtime project identity.
            "{} transaction failure detail has no attempt evidence.",
            "AUR"));
    }

    if(work_item.status == AurUpdateWorkItemExecutionStatus::NotAttempted &&
       work_item.production_outcome.has_value()) {
        throw std::logic_error(localization::format_translated_message(
            // TRANSLATORS: AUR is a runtime project identity.
            "An unattempted {} work item unexpectedly has a production outcome.",
            "AUR"));
    }
    if(work_item.production_outcome.has_value()) {
        static_cast<void>(format_production_source_build_staged_outcome(
            work_item.package_base, *work_item.production_outcome));
    }

    static_cast<void>(failure_detail_summary(
        work_item.failure_kind, &work_item.failure_detail));
}

bool is_ordinary_singular_success(
    const AurUpdateWorkItemExecutionResult& work_item) noexcept {
    if(work_item.child_results.size() != 1 ||
       !work_item.unselected_artifacts.empty() ||
       work_item.failure_kind != AurUpdateWorkItemFailureKind::None ||
       (work_item.status != AurUpdateWorkItemExecutionStatus::Updated &&
        work_item.status != AurUpdateWorkItemExecutionStatus::NoChange)) {
        return false;
    }
    const AurUpdateChildExecutionResult& child =
        work_item.child_results.front();
    return work_item.package_base == child.required_package_name &&
           (child.status == AurUpdateChildExecutionStatus::Installed ||
            child.status == AurUpdateChildExecutionStatus::SkippedAsNeeded);
}

std::string child_outcome_label(
    const AurUpdateWorkItemExecutionResult& work_item,
    AurUpdateChildExecutionStatus status) {
    if(work_item.status == AurUpdateWorkItemExecutionStatus::Cancelled) {
        return localization::translate_message("Cancelled");
    }
    if(status == AurUpdateChildExecutionStatus::NotAttempted && work_item.devel_execution) {
        const auto operation = work_item.devel_execution->operation;
        if(operation == DevelSourceArtifactInstallOperation::Succeeded) return localization::translate_message("transaction succeeded; exact installed proof unavailable");
        if(operation == DevelSourceArtifactInstallOperation::OutcomeUnknown) return localization::format_translated_message("transaction outcome unknown; installed artifact unverified. Check the actual installed package state and {} log before retrying.", "pacman");
        if(operation == DevelSourceArtifactInstallOperation::Failed) return localization::translate_message("transaction failed; package effects unverified");
    }
    switch(status) {
        case AurUpdateChildExecutionStatus::BootstrapSkipped:
            // Dependency work skipped with an independent root may have no
            // decision of its own. Never infer one from prompt text or argv.
            if(work_item.bootstrap_decision) {
                switch(work_item.bootstrap_decision->state) {
                    case AurUpdateBootstrapDecisionState::Declined:
                        return localization::translate_message("skipped: devel tracking bootstrap was declined; rerun when ready to review the source");
                    case AurUpdateBootstrapDecisionState::InteractionUnavailable:
                        return localization::translate_message("skipped: devel tracking bootstrap interaction was unavailable; enable interactive source review before retrying");
                    case AurUpdateBootstrapDecisionState::ObservationChanged:
                        return localization::translate_message("skipped: source/update observation changed before bootstrap; re-check the current state before retrying");
                    case AurUpdateBootstrapDecisionState::Accepted:
                        break;
                }
            }
            return localization::translate_message("skipped: devel tracking bootstrap");
        case AurUpdateChildExecutionStatus::Installed:
            return localization::translate_message("installed / updated");
        case AurUpdateChildExecutionStatus::SkippedAsNeeded:
            return localization::translate_message(
                "skipped as needed / no change");
        case AurUpdateChildExecutionStatus::InstalledCleanupFailed:
            return localization::translate_message(
                "installed / updated, but cleanup failed");
        case AurUpdateChildExecutionStatus::SkippedAsNeededCleanupFailed:
            return localization::translate_message(
                "skipped as needed / no change, but cleanup failed");
        case AurUpdateChildExecutionStatus::NotAttempted:
            // Decisions are collected before dispatch. An accepted item may
            // be first in the plan when a later decision cancels the invocation.
            if(work_item.status == AurUpdateWorkItemExecutionStatus::NotAttempted && work_item.bootstrap_decision) return localization::translate_message("not attempted");
            return work_item.status == AurUpdateWorkItemExecutionStatus::NotAttempted
                       ? localization::translate_message(
                             "not attempted: prior work item stopped")
                       : localization::translate_message("no successful outcome");
    }
    throw std::logic_error(localization::format_translated_message(
        // TRANSLATORS: AUR is a runtime project identity.
        "Unknown {} child execution status.", "AUR"));
}

std::string child_summary_line(
    const AurUpdateWorkItemExecutionResult& work_item,
    const AurUpdateChildExecutionResult& child, bool shared_not_attempted, bool stopped_before_dispatch) {
    if(child.selected_artifact.has_value()) {
        return localization::format_translated_message(
                   // TRANSLATORS: Package names and version are runtime data.
                   "  required child: {} -> {} {}",
                   child.required_package_name,
                   child.selected_artifact->package_name,
                   child.selected_artifact->full_version) +
               " (" + install_reason_label(child.desired_install_reason) +
               "): " + child_outcome_label(work_item, child.status);
    }
    const auto outcome = [&] {
        if(shared_not_attempted) return localization::translate_message("not attempted: the shared devel tracking bootstrap did not proceed");
        if(stopped_before_dispatch && work_item.status == AurUpdateWorkItemExecutionStatus::NotAttempted && child.status == AurUpdateChildExecutionStatus::NotAttempted) return localization::translate_message("not attempted");
        return child_outcome_label(work_item, child.status);
    };
    return localization::format_translated_message(
               // TRANSLATORS: The placeholder is a package name.
               "  required child: {}", child.required_package_name) +
           " (" + install_reason_label(child.desired_install_reason) +
           "): " + outcome();
}

bool should_print_failure(AurUpdateWorkItemFailureKind kind) {
    switch(kind) {
        case AurUpdateWorkItemFailureKind::None:
        case AurUpdateWorkItemFailureKind::PriorWorkItemStopped:
            return false;
        case AurUpdateWorkItemFailureKind::AuthoritativeExecutionIncomplete:
            return true;
        case AurUpdateWorkItemFailureKind::BuildOrInstallFailed:
        case AurUpdateWorkItemFailureKind::CleanupFailedAfterPackageTransaction:
        case AurUpdateWorkItemFailureKind::UnknownException:
            return true;
    }
    throw std::logic_error(localization::format_translated_message(
        // TRANSLATORS: AUR is a runtime project identity.
        "Unknown {} work-item failure kind.", "AUR"));
}

std::string closure_acquisition_stage_label(PinnedClosureStage stage) {
    switch(stage) {
        case PinnedClosureStage::Input: return localization::translate_message("input validation");
        case PinnedClosureStage::WorkspaceCreation: return localization::translate_message("workspace creation");
        case PinnedClosureStage::RootObservation: return localization::translate_message("root source observation");
        case PinnedClosureStage::RootAcquisition: return localization::translate_message("root source acquisition");
        case PinnedClosureStage::Declaration: return localization::translate_message("submodule declarations");
        case PinnedClosureStage::ChildAcquisition: return localization::translate_message("submodule acquisition");
        case PinnedClosureStage::ObjectProof: return localization::translate_message("object verification");
        case PinnedClosureStage::RecursiveTraversal: return localization::translate_message("recursive source traversal");
        case PinnedClosureStage::Cleanup: return localization::translate_message("cleanup");
    }
    return localization::translate_message("unknown source acquisition stage");
}

std::string closure_acquisition_reason_label(PinnedClosureFailureReason reason) {
    switch(reason) {
        case PinnedClosureFailureReason::InvalidSelection: return localization::translate_message("invalid source selection");
        case PinnedClosureFailureReason::UnsupportedTransport: return localization::translate_message("unsupported source transport");
        case PinnedClosureFailureReason::MalformedObservation: return localization::translate_message("malformed source observation");
        case PinnedClosureFailureReason::DeclarationMismatch: return localization::translate_message("submodule declaration mismatch");
        case PinnedClosureFailureReason::MalformedDeclaration: return localization::translate_message("malformed submodule declaration");
        case PinnedClosureFailureReason::UnsupportedUpdatePolicy: return localization::translate_message("unsupported submodule update policy");
        case PinnedClosureFailureReason::UnsafePath: return localization::translate_message("unsafe source path");
        case PinnedClosureFailureReason::PinnedObjectUnavailable: return localization::translate_message("pinned source object unavailable");
        case PinnedClosureFailureReason::UnexpectedObjectType: return localization::translate_message("unexpected source object type");
        case PinnedClosureFailureReason::ObjectFormatMismatch: return localization::translate_message("source object format mismatch");
        case PinnedClosureFailureReason::MalformedTree: return localization::translate_message("malformed source tree");
        case PinnedClosureFailureReason::UnsafeFilesystem: return localization::translate_message("unsafe source filesystem");
        case PinnedClosureFailureReason::IdentityChanged: return localization::translate_message("source identity changed");
        case PinnedClosureFailureReason::MalformedRepository: return localization::translate_message("malformed source repository");
        case PinnedClosureFailureReason::ResourceLimitExceeded: return localization::translate_message("source acquisition resource limit exceeded");
        case PinnedClosureFailureReason::Cancelled: return localization::translate_message("source acquisition cancelled");
        case PinnedClosureFailureReason::GitProcessFailed: return localization::format_translated_message("{} process failed", "Git");
        case PinnedClosureFailureReason::IoFailure: return localization::translate_message("source acquisition I/O failure");
        case PinnedClosureFailureReason::CreationFailed: return localization::translate_message("source workspace creation failed");
        case PinnedClosureFailureReason::RecursiveCycle: return localization::translate_message("recursive submodule cycle");
    }
    return localization::translate_message("unknown source acquisition reason");
}

void append_closure_acquisition_failure(AurUpdateCliPresentation& presentation, const PinnedClosureFailure& failure) {
    // Diagnostic-only projection: neither process success nor cleanup changes
    // the original acquisition reason or the enclosing operation disposition.
    presentation.error_lines.push_back(localization::format_translated_message(
        // TRANSLATORS: The placeholders are the acquisition stage and failure reason.
        "    source closure acquisition failed during {}: {}",
        closure_acquisition_stage_label(failure.stage), closure_acquisition_reason_label(failure.reason)));
    if(failure.error_number) presentation.error_lines.push_back(localization::format_translated_message(
        "    source acquisition errno: {}", *failure.error_number));
    if(failure.process) {
        const auto& process = *failure.process;
        presentation.error_lines.push_back(std::visit([](const auto& outcome) -> std::string {
            using Outcome = std::decay_t<decltype(outcome)>;
            if constexpr(std::is_same_v<Outcome, BoundedProcessExited>)
                return localization::format_translated_message("    {} process exit code: {}", "Git", outcome.exit_code);
            else if constexpr(std::is_same_v<Outcome, BoundedProcessSignaled>)
                return localization::format_translated_message("    {} process terminated by signal: {}", "Git", outcome.signal_number);
            else if constexpr(std::is_same_v<Outcome, BoundedProcessLaunchOrSetupFailure>)
                return localization::format_translated_message("    {} process launch/setup failed (errno {})", "Git", outcome.error_number);
            else if constexpr(std::is_same_v<Outcome, BoundedProcessIoOrWaitFailure>)
                return localization::format_translated_message("    {} process I/O/wait failed (errno {})", "Git", outcome.error_number);
            else if constexpr(std::is_same_v<Outcome, BoundedProcessTimedOut>)
                return localization::format_translated_message("    {} process timed out", "Git");
            else
                return localization::format_translated_message("    {} process output limit exceeded ({} bytes)", "Git", outcome.capture_limit);
        },
                                                      process.outcome));
        if(process.cancellation_signal) presentation.error_lines.push_back(localization::format_translated_message(
            "    source acquisition cancellation signal: {}", *process.cancellation_signal));
    }
    if(!failure.cleanup.succeeded()) presentation.error_lines.push_back(localization::translate_message(
        "    source acquisition cleanup incomplete; temporary source data may remain"));
}

void append_work_item_presentation(
    AurUpdateCliPresentation& presentation,
    const AurUpdateWorkItemExecutionResult& work_item, const AurUpdateOperationResult& result) {
    require_coherent_work_item(work_item);
    if(work_item.production_outcome.has_value()) {
        ReviewedSourceProductionOutcomePresentation reviewed =
            format_production_source_build_staged_outcome(
                work_item.package_base,
                *work_item.production_outcome);
        presentation.summary_lines.insert(
            presentation.summary_lines.end(),
            std::make_move_iterator(reviewed.info_lines.begin()),
            std::make_move_iterator(reviewed.info_lines.end()));
    }
    if(!is_ordinary_singular_success(work_item)) {
        presentation.summary_lines.push_back(
            localization::format_translated_message(
                // TRANSLATORS: The placeholders are the PackageBase metadata-key
                // identity and a package-base identity.
                "{} result: {}", "PackageBase", work_item.package_base));
        for(const AurUpdateChildExecutionResult& child :
            work_item.child_results) {
            const bool shared_not_attempted = work_item.bootstrap_decision && std::any_of(result.targets.begin(), result.targets.end(), [&](const auto& target) {
                                                  return target.execution_work_item_index == work_item.work_item_index &&
                                                         target.update.installed_name == child.required_package_name && target.bootstrap_decision == work_item.bootstrap_decision &&
                                                         skipped_shared_bootstrap(target);
                                              });
            const bool stopped_before_dispatch = !result.selected_repository_provider_transaction.is_success() ||
                                                 (result.execution_phase && *result.execution_phase != AurUpdateInvocationExecutionPhase::WorkItems);
            presentation.summary_lines.push_back(
                child_summary_line(work_item, child, shared_not_attempted, stopped_before_dispatch));
        }
        for(const ArtifactPackageIdentity& identity :
            work_item.unselected_artifacts) {
            presentation.summary_lines.push_back(
                localization::format_translated_message(
                    // TRANSLATORS: The placeholders are package identity and version.
                    "  produced artifact: {} {} (not selected; not installed)",
                    identity.package_name, identity.full_version));
        }
    }

    if(!should_print_failure(work_item.failure_kind)) return;
    presentation.error_lines.push_back(
        localization::format_translated_message(
            // TRANSLATORS: The placeholders are the PackageBase metadata-key
            // identity and a package-base identity.
            "  execution failure for {} {}:", "PackageBase",
            work_item.package_base) +
        " " + failure_detail_summary(work_item.failure_kind, &work_item.failure_detail));
    if(work_item.devel_execution && work_item.devel_execution->closure_failure)
        append_closure_acquisition_failure(presentation, *work_item.devel_execution->closure_failure);
    if(!work_item.transaction_failure.has_value()) return;

    const bool detail_is_transaction = std::holds_alternative<
        AurUpdatePackageTransactionFailureSnapshot>(
        work_item.failure_detail);
    if(!detail_is_transaction) {
        presentation.error_lines.push_back(
            localization::translate_message(
                "    package transaction evidence:") +
            " " + transaction_failure_summary(*work_item.transaction_failure));
    }
    for(const AurUpdatePackageTransactionAttempt& attempt :
        work_item.transaction_failure->attempted_artifacts) {
        presentation.error_lines.push_back(
            localization::format_translated_message(
                // TRANSLATORS: The placeholders are package identity and version.
                "    transaction attempt: {} {}",
                attempt.identity.package_name,
                attempt.identity.full_version) +
            " (" + install_reason_label(attempt.desired_reason) + ")");
    }
}

} // namespace

std::string aur_update_cli_target_failure_summary(
    const AurUpdateOperationTargetResult& target) {
    if(!target.execution_failure_kind.has_value() ||
       *target.execution_failure_kind == AurUpdateWorkItemFailureKind::None) {
        // Preparation can fail before any execution result exists. Use only
        // this target's attributed payload; an execution failure above None
        // must still pass through its existing validation and projection.
        for(const AurUpdatePreparationIssue& issue : target.preparation_issues) {
            if(issue.reviewed_source_failure.has_value()) {
                return reviewed_source_production_failure_diagnostic(
                    *issue.reviewed_source_failure);
            }
        }
        return localization::translate_message(
            "failure category unavailable");
    }
    const AurUpdateWorkItemFailureDetail* detail =
        target.execution_failure_detail.has_value()
            ? &*target.execution_failure_detail
            : nullptr;
    return failure_detail_summary(*target.execution_failure_kind, detail);
}

bool skipped_shared_bootstrap(const AurUpdateOperationTargetResult& target) noexcept {
    return target.status == AurUpdateOperationTargetStatus::NotAttempted &&
           target.bootstrap_decision && target.bootstrap_decision->state != AurUpdateBootstrapDecisionState::Accepted &&
           !target.bootstrap_skipped_roots.empty() && !has_aur_update_bootstrap_intent(target.update);
}

AurUpdateCliPresentation format_aur_update_cli_presentation(
    const AurUpdateOperationResult& result) {
    AurUpdateCliPresentation presentation;
    if(result.review_policy_diagnostic) presentation.error_lines.push_back(terminal_safe_text::escape_utf8(*result.review_policy_diagnostic));
    const SelectedRepositoryProviderTransactionResult& provider_transaction =
        result.selected_repository_provider_transaction;
    using ProviderStatus = SelectedRepositoryProviderTransactionStatus;
    if(!provider_transaction.is_success() && (!provider_transaction.diagnostic || provider_transaction.diagnostic->empty()))
        throw std::logic_error(localization::translate_message(
            "Failed selected repository provider transaction has no diagnostic."));
    if(provider_transaction.status == ProviderStatus::BlockedBeforeExecution) {
        // A policy fence already owns the explanation when it blocked dispatch.
        if(!result.review_policy_diagnostic)
            presentation.error_lines.push_back(localization::translate_message(
                "  selected repository provider transaction did not start: preflight blocked installation."));
    } else if(provider_transaction.status == ProviderStatus::OutcomeUnknown) {
        presentation.error_lines.push_back(localization::translate_message(
            "  selected repository provider transaction outcome unknown: check the installed packages before retrying."));
    } else if(provider_transaction.status == ProviderStatus::Failed) {
        presentation.error_lines.push_back(
            localization::format_translated_message(
                "  selected repository provider transaction failed: {}",
                terminal_safe_text::escape_utf8(*provider_transaction.diagnostic)));
    }
    std::set<std::size_t> presented_failure_work_items;
    for(const AurUpdateWorkItemExecutionResult& work_item :
        result.execution_work_items) {
        append_work_item_presentation(presentation, work_item, result);
        if(should_print_failure(work_item.failure_kind)) {
            presented_failure_work_items.insert(work_item.work_item_index);
        }
    }

    // Correlationが壊れwork-item snapshotを失ったdefensive resultでも、targetの
    // typed decisive failureだけはraw diagnosticなしで一度表示する。
    for(const AurUpdateOperationTargetResult& target : result.targets) {
        if(!target.execution_failure_kind.has_value() ||
           !should_print_failure(*target.execution_failure_kind)) {
            continue;
        }
        if(target.execution_work_item_index.has_value() &&
           presented_failure_work_items.contains(
               *target.execution_work_item_index)) {
            continue;
        }
        if(target.execution_work_item_index.has_value()) {
            presented_failure_work_items.insert(
                *target.execution_work_item_index);
        }
        presentation.error_lines.push_back(
            localization::translate_message("  execution failure:") +
            " " + aur_update_cli_target_failure_summary(target));
    }
    return presentation;
}

namespace {

constexpr std::string_view AUR_SERVICE = "AUR";

void append_cross_source_version_lock_line(
    std::string& output, std::string_view line) {
    output.append(line);
    output.push_back('\n');
}

void append_coordinated_transition_plan(
    std::string& output, const CrossSourceCoordinatedTransitionPlan& plan) {
    const auto line = [&](const std::string& text) { append_cross_source_version_lock_line(output, text); };
    switch(plan.status) {
        case CrossSourceTransitionPlanStatus::Blocked:
            line(localization::translate_message("Coordinated transition candidate: blocked by replacement or removal constraints."));
            return;
        case CrossSourceTransitionPlanStatus::Incomplete:
            line(localization::translate_message("Coordinated transition candidate: incomplete evidence (including installed identity, runtime dependencies, or install reason)."));
            return;
        case CrossSourceTransitionPlanStatus::Ambiguous:
            line(localization::translate_message("Coordinated transition candidate: ambiguous identity or replacement."));
            return;
        case CrossSourceTransitionPlanStatus::Unsupported:
            line(localization::translate_message("Coordinated transition candidate: unsupported relation or multiple candidates requiring coordination."));
            return;
        case CrossSourceTransitionPlanStatus::ReadOnlyReady: break;
    }
    const auto& evidence = plan.correlation.evidence;
    const auto& removed = evidence.installed_consumer.package;
    const auto& repository = evidence.repository_upgrade.repository_candidate;
    const auto& replacement = std::get<AurReplacementCandidateQuerySuccess>(evidence.aur_replacement).candidates.at(0);
    line(localization::translate_message("Possible coordinated transition (structure supported by read-only evidence):"));
    // TRANSLATORS: The placeholders are an installed package name and version.
    line(localization::format_translated_message("  1. temporarily remove: {} {}", removed.package_name, *removed.package_version.version()));
    // TRANSLATORS: The placeholders are a relevant repository candidate name and version; this phase is a full system upgrade.
    line(localization::format_translated_message("  2. repository system upgrade; observed relevant candidate: {} {}", repository.package_name, *repository.package_version->version()));
    // TRANSLATORS: The placeholders are an AUR child package name, version, the literal metadata key "PackageBase", and its value.
    line(localization::format_translated_message("  3. rebuild/install: {} {} ({}: {})", replacement.package_name, *replacement.package_version.version(), "PackageBase", replacement.package_base));
    line(plan.expected_install_reason == InstalledPackageReason::Dependency
             ? localization::translate_message("     preserve install reason: dependency")
             : localization::translate_message("     preserve install reason: explicit"));
    // TRANSLATORS: The placeholders are the replacement package and its exact runtime requirement.
    line(localization::format_translated_message("  4. verify resulting relation: {} requires {}; the observed repository candidate satisfies it", replacement.package_name, plan.correlation.replacement_requirement->raw_specification()));
    line(localization::translate_message("This read-only plan is not execution authority. Execution requires explicit confirmation and fresh mutation-time revalidation."));
    line(localization::translate_message("The transition is non-atomic: a later failure may leave the removed package absent. No automatic rollback is implied."));
    line(localization::format_translated_message("Dry-run remains read-only. Actual execution requires a separate explicit approval; {} is not approval.", "--noconfirm"));
}

bool append_cross_source_version_lock_replacement(
    std::string& output,
    const CrossSourceVersionLockAssessment& assessment) {
    switch(assessment.status) {
        case CrossSourceVersionLockStatus::CompatibleReplacement:
        case CrossSourceVersionLockStatus::IncompatibleReplacement: {
            const auto* query =
                std::get_if<AurReplacementCandidateQuerySuccess>(
                    &assessment.evidence.aur_replacement);
            if(query == nullptr || query->candidates.size() != 1U ||
               !assessment.replacement_requirement.has_value()) {
                return false;
            }
            const AurPackageConstraintMetadata& replacement =
                query->candidates.front();
            const std::string* replacement_version =
                replacement.package_version.version();
            if(replacement.package_name.empty() || replacement_version == nullptr) {
                return false;
            }
            // TRANSLATORS: The placeholders are the service name "AUR", an AUR
            // package name, and its version.
            append_cross_source_version_lock_line(
                output,
                localization::format_translated_message(
                    "    observed {} replacement candidate: {} {}",
                    AUR_SERVICE, replacement.package_name,
                    *replacement_version));
            // TRANSLATORS: The placeholder is one validated dependency expression.
            append_cross_source_version_lock_line(
                output,
                localization::format_translated_message(
                    "    replacement requirement: {}",
                    assessment.replacement_requirement->raw_specification()));
            if(assessment.status ==
               CrossSourceVersionLockStatus::CompatibleReplacement) {
                append_cross_source_version_lock_line(
                    output,
                    localization::translate_message(
                        "    replacement metadata: the direct runtime requirement matches the observed repository candidate"));
            } else {
                append_cross_source_version_lock_line(
                    output,
                    localization::translate_message(
                        "    replacement metadata: the direct runtime requirement does not match the observed repository candidate"));
            }
            return true;
        }
        case CrossSourceVersionLockStatus::MissingReplacement:
            if(!std::holds_alternative<AurReplacementCandidateNotFound>(
                   assessment.evidence.aur_replacement)) {
                return false;
            }
            append_cross_source_version_lock_line(
                output,
                localization::format_translated_message(
                    // TRANSLATORS: The placeholder is the service name
                    // "AUR".
                    "    observed {} replacement: a matching candidate was not found",
                    AUR_SERVICE));
            return true;
        case CrossSourceVersionLockStatus::Unknown:
            append_cross_source_version_lock_line(
                output,
                localization::translate_message(
                    "    replacement metadata: compatibility could not be determined"));
            return true;
        case CrossSourceVersionLockStatus::QueryFailure:
            if(!std::holds_alternative<AurReplacementCandidateQueryFailure>(
                   assessment.evidence.aur_replacement)) {
                return false;
            }
            append_cross_source_version_lock_line(
                output,
                localization::format_translated_message(
                    // TRANSLATORS: The placeholder is the service name
                    // "AUR".
                    "    observed {} replacement: metadata could not be queried",
                    AUR_SERVICE));
            return true;
        case CrossSourceVersionLockStatus::Ambiguous:
            append_cross_source_version_lock_line(
                output,
                localization::format_translated_message(
                    // TRANSLATORS: The placeholder is the service name
                    // "AUR".
                    "    observed {} replacement: evidence is ambiguous",
                    AUR_SERVICE));
            return true;
    }
    return false;
}

} // namespace

std::string format_cross_source_transition_plan(const CrossSourceCoordinatedTransitionPlan& plan) {
    std::string output;
    append_coordinated_transition_plan(output, plan);
    return output;
}

std::optional<std::string>
format_cross_source_version_lock_cli_presentation(
    const CrossSourceVersionLockCorrelationResult& correlation) noexcept try {
    const bool is_preflight = correlation.basis ==
                              CrossSourceVersionLockObservationBasis::BeforeRepositoryMutation;
    const std::string preflight_basis = is_preflight
                                            ? localization::translate_message(
                                                  "Read-only version-lock preflight uses current local/sync databases without refreshing them; candidates may change during the repository update and are not selected transaction targets.")
                                            : std::string{};
    if(correlation.failure.has_value() || !correlation.observation.has_value() ||
       correlation.observation->status == CrossSourceVersionLockObservationStatus::Failed) {
        if(!is_preflight) return std::nullopt;
        return "\n" + preflight_basis + "\n" + localization::translate_message("Version-lock preflight observation failed; candidate absence is not established. This diagnostic does not change the repository transaction policy.") + "\n";
    }
    if(correlation.possible_blocker_assessment_indices.empty()) {
        if(is_preflight && correlation.observation->status == CrossSourceVersionLockObservationStatus::Partial) {
            return "\n" + preflight_basis + "\n" + localization::translate_message("Version-lock preflight observation is partial; candidate absence is not established. This diagnostic does not change the repository transaction policy.") + "\n";
        }
        return std::nullopt;
    }

    const CrossSourceVersionLockObservationStatus observation_status =
        correlation.observation->status;
    if(observation_status != CrossSourceVersionLockObservationStatus::Complete &&
       observation_status != CrossSourceVersionLockObservationStatus::Partial) {
        // Failed observation currently returns before candidate assessment. Do
        // not turn an incoherent synthetic index into public evidence.
        return std::nullopt;
    }

    const std::size_t candidate_count =
        correlation.possible_blocker_assessment_indices.size();
    const unsigned long plural_count =
        static_cast<unsigned long>(candidate_count);
    std::string output = "\n";
    if(is_preflight) append_cross_source_version_lock_line(output, preflight_basis);
    // TRANSLATORS: The first placeholder is the service name "AUR"; the
    // second is the number of possible metadata correlations shown below.
    append_cross_source_version_lock_line(
        output,
        localization::format_translated_plural_message(
            "Possible repository/{} cross-source version-lock candidate: {}",
            "Possible repository/{} cross-source version-lock candidates: {}",
            plural_count, AUR_SERVICE, candidate_count));

    // POLICY(#460): Slice 4's index vector is the sole public-inclusion
    // authority. Presentation must not recompute or strengthen blocker status.
    std::set<std::size_t> rendered_indices;
    for(const std::size_t assessment_index :
        correlation.possible_blocker_assessment_indices) {
        if(!rendered_indices.insert(assessment_index).second) {
            return std::nullopt;
        }
        const CrossSourceVersionLockAssessment& assessment =
            correlation.assessments.at(assessment_index);
        const RepositoryUpgradeCandidate& repository_upgrade =
            assessment.evidence.repository_upgrade;
        const RepositoryPackagePresent& repository_candidate =
            repository_upgrade.repository_candidate;
        const InstalledCrossSourceVersionLockConsumer& installed_consumer =
            assessment.evidence.installed_consumer;
        const std::string* installed_repository_version =
            repository_upgrade.installed_package.observed_version.version();
        const std::string* repository_candidate_version =
            repository_candidate.package_version.has_value()
                ? repository_candidate.package_version->version()
                : nullptr;
        const std::string* installed_consumer_version =
            installed_consumer.package.package_version.version();
        if(repository_candidate.package_name.empty() ||
           repository_candidate.repository_name.empty() ||
           installed_consumer.package.package_name.empty() ||
           installed_repository_version == nullptr ||
           repository_candidate_version == nullptr ||
           installed_consumer_version == nullptr) {
            return std::nullopt;
        }

        append_cross_source_version_lock_line(output, "");
        // TRANSLATORS: The placeholder is a repository package name.
        append_cross_source_version_lock_line(
            output,
            localization::format_translated_message(
                "  - repository package: {}",
                repository_candidate.package_name));
        // TRANSLATORS: The placeholder is the installed package version.
        append_cross_source_version_lock_line(
            output,
            localization::format_translated_message(
                "    installed version: {}",
                *installed_repository_version));
        // TRANSLATORS: The placeholders are a repository package name, its
        // observed version, and the configured repository name.
        append_cross_source_version_lock_line(
            output,
            localization::format_translated_message(
                "    observed repository candidate: {} {} (repository: {})",
                repository_candidate.package_name,
                *repository_candidate_version,
                repository_candidate.repository_name));
        // TRANSLATORS: The placeholders are an installed foreign package name
        // and version. "foreign" does not assert historical AUR provenance.
        append_cross_source_version_lock_line(
            output,
            localization::format_translated_message(
                "    installed foreign package: {} {}",
                installed_consumer.package.package_name,
                *installed_consumer_version));
        // TRANSLATORS: The placeholder is one validated installed dependency
        // expression.
        append_cross_source_version_lock_line(
            output,
            localization::format_translated_message(
                "    installed requirement: {}",
                installed_consumer.requirement.raw_specification()));
        if(!append_cross_source_version_lock_replacement(output, assessment)) {
            return std::nullopt;
        }
    }

    if(observation_status ==
       CrossSourceVersionLockObservationStatus::Partial) {
        append_cross_source_version_lock_line(output, "");
        append_cross_source_version_lock_line(
            output,
            localization::translate_message(
                "  The supplemental candidate observation was incomplete."));
    }

    append_cross_source_version_lock_line(output, "");
    if(is_preflight) {
        for(const auto& plan : correlation.transition_plans) {
            append_coordinated_transition_plan(output, plan);
        }
    }
    if(!is_preflight) {
        append_cross_source_version_lock_line(
            output,
            localization::translate_message(
                "The observed repository candidate is metadata evidence only; this correlation does not identify the cause of the system update failure."));
    }
    append_cross_source_version_lock_line(
        output,
        localization::format_translated_message(
            // TRANSLATORS: The placeholders are the project name
            // "Moguet" and service name "AUR".
            "{} did not perform a coordinated repository/{} update; review the displayed versions and dependency constraints manually.",
            application_identity::PROJECT_NAME, AUR_SERVICE));
    return output;
} catch(...) {
    // Secondary formatting must not replace the primary repository failure.
    return std::nullopt;
}
