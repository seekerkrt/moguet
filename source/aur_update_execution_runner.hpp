#pragma once

#include <exception>

#include "aur_update_execution_preparation.hpp"
#include "interactive_confirmation.hpp"
#include "process.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <variant>
#include <vector>

struct AppConfig;

enum class AurUpdateWorkItemExecutionStatus {
    Updated,
    NoChange,
    Failed,
    UpdatedCleanupFailed,
    NoChangeCleanupFailed,
    NotAttempted,
    Cancelled,
    BootstrapSkipped,
};

enum class AurUpdateWorkItemFailureKind {
    None,
    BuildOrInstallFailed,
    AuthoritativeExecutionIncomplete,
    CleanupFailedAfterPackageTransaction,
    UnknownException,
    PriorWorkItemStopped,
};

enum class AurUpdateInvocationExecutionStatus {
    Completed,
    StoppedOnProviderTransactionFailure,
    StoppedOnWorkItemFailure,
    StoppedAfterPackageCleanupFailure,
    StoppedOnWorkItemCancellation,
    BlockedByReviewPolicy,
};

enum class AurUpdateChildExecutionStatus {
    Installed,
    SkippedAsNeeded,
    InstalledCleanupFailed,
    SkippedAsNeededCleanupFailed,
    NotAttempted,
    BootstrapSkipped,
};

enum class AurUpdateSourceBuildFailureCategory {
    Build,
    ArtifactValidation,
    ArtifactIdentity,
    InstallPreparation,
    InstallTransaction,
    PatchCustomizationSave,
    Other,
};

struct AurUpdateSourceBuildFailureSnapshot {
    AurUpdateSourceBuildFailureCategory category =
        AurUpdateSourceBuildFailureCategory::Other;
    std::string diagnostic;
    std::optional<ReviewedSourceProductionFailure>
        reviewed_source_failure;
    std::exception_ptr failure_exception = nullptr;
};

enum class AurUpdatePackageTransactionFailureCategory {
    CommandFailed,
    CommandExecutionFailed,
    Other,
};

using AurUpdatePackageTransactionAttempt =
    PackageBaseArtifactInstallTransactionAttempt;

struct AurUpdatePackageTransactionFailureSnapshot {
    AurUpdatePackageTransactionFailureCategory category =
        AurUpdatePackageTransactionFailureCategory::Other;
    std::vector<AurUpdatePackageTransactionAttempt> attempted_artifacts;
    std::optional<int> exit_code;
    std::string diagnostic;
};

enum class AurUpdateExecutionCorrelationFailureReason {
    PackageBaseMismatch,
    DesiredInstallReasonMismatch,
    SelectedArtifactIdentityMismatch,
    EmptySelectedArtifactVersion,
    UnknownChildOutcome,
    DuplicateSelectedChild,
    MissingSelectedChild,
    ExtraSelectedChild,
    InvalidUnselectedArtifactIdentity,
    SelectedAndUnselectedIdentityOverlap,
    DuplicateUnselectedArtifactIdentity,
};

struct AurUpdateExecutionCorrelationFailure {
    AurUpdateExecutionCorrelationFailureReason reason =
        AurUpdateExecutionCorrelationFailureReason::
            PackageBaseMismatch;
    std::optional<std::size_t> required_child_index;
    std::optional<std::string> package_name;
    std::string diagnostic;
};

using AurUpdateWorkItemFailureDetail = std::variant<
    std::monostate,
    PackageBaseArtifactIdentitySelectionFailure,
    MixedPackageBaseInstallReasonUnsupported,
    AutomaticAurVersionGuardFailure,
    PackageMetadataFailure,
    TrustedCacheFailure,
    AurUpdateSourceBuildFailureSnapshot,
    AurUpdatePackageTransactionFailureSnapshot,
    AurUpdateExecutionCorrelationFailure>;

enum class AurUpdateBootstrapDecisionState { Accepted,
                                             Declined,
                                             ObservationChanged,
                                             InteractionUnavailable };
struct AurUpdateBootstrapDecision {
    AurUpdateBootstrapDecisionState state;
    std::optional<ConfirmationResult> confirmation;
    bool operator==(const AurUpdateBootstrapDecision&) const = default;
};

// Preparationが確定したrequired child attributionを最初からowned保持し、
// transaction成功時だけselected identity/outcomeを埋める。
struct AurUpdateChildExecutionResult {
    std::size_t work_item_index = 0;
    std::size_t build_plan_order_index = 0;
    std::size_t required_child_index = 0;
    std::string package_base;
    std::string required_package_name;
    DesiredInstallReason desired_install_reason =
        static_cast<DesiredInstallReason>(-1);
    std::vector<std::size_t> affected_update_plan_indices;
    std::vector<RootTargetIdentity> affected_roots;
    std::vector<PackageRole> roles;
    std::optional<ArtifactPackageIdentity> selected_artifact;
    AurUpdateChildExecutionStatus status =
        AurUpdateChildExecutionStatus::NotAttempted;
};

struct AurUpdateGitObservationCancellation {
    int signal_number;
    BoundedProcessOutcome outcome;
};

// 1 PackageBaseのexecution outcomeと、次段のtarget-level reducerに必要な
// update target/root attributionをowned snapshotとして保持する。
struct AurUpdateWorkItemExecutionResult {
    std::size_t work_item_index = 0;
    std::size_t build_plan_order_index = 0;
    std::string package_name;
    std::string package_base;
    std::vector<std::string> plan_package_names;

    std::vector<std::size_t> affected_update_plan_indices;
    std::vector<RootTargetIdentity> affected_roots;
    std::optional<ProductionSourceBuildStagedOutcome>
        production_outcome;

    // child_resultsがtarget projectionのauthority。unselected artifactは
    // attributionを持たず、diagnostic/presentation snapshotに限定する。
    std::vector<AurUpdateChildExecutionResult> child_results;
    std::vector<ArtifactPackageIdentity> unselected_artifacts;
    // Transaction correlation failureでも、success outcomeとは独立したsafe
    // attempt/category/exit snapshotを失わない。
    std::optional<AurUpdatePackageTransactionFailureSnapshot>
        transaction_failure;

    AurUpdateWorkItemExecutionStatus status =
        AurUpdateWorkItemExecutionStatus::NotAttempted;
    AurUpdateWorkItemFailureKind failure_kind =
        AurUpdateWorkItemFailureKind::PriorWorkItemStopped;
    AurUpdateWorkItemFailureDetail failure_detail;
    std::optional<std::string> diagnostic;
    std::optional<ReviewedDevelExecutionSnapshot> devel_execution = std::nullopt;
    // Confirmation authority is independent of ordinary execution failure.
    std::optional<ConfirmationCancelled> cancellation = std::nullopt;
    std::optional<AurUpdateBootstrapDecision> bootstrap_decision = std::nullopt;
    // Original query-plan indices, not names or compacted work-item indices.
    std::vector<std::size_t> bootstrap_skipped_roots = {};
    // Acquisition process cancellation is not a confirmation token. Also retains
    // cleanup consequences accompanying review failure/cancellation or S3.
    std::optional<RecipeAcquisitionFailure> recipe_acquisition_failure = std::nullopt;
    std::optional<AurUpdateGitObservationCancellation> observation_cancellation = std::nullopt;
};

// An observation can be cancelled before the prompt, after explicit
// approval, or at work entry. It never supplies a confirmation decision.
inline bool has_consistent_cancellation_origin(const AurUpdateWorkItemExecutionResult& item) noexcept {
    const bool cancelled = item.status == AurUpdateWorkItemExecutionStatus::Cancelled;
    if(item.observation_cancellation) {
        return cancelled && item.observation_cancellation->signal_number > 0 &&
               !item.cancellation && !item.recipe_acquisition_failure &&
               (!item.bootstrap_decision || item.bootstrap_decision->state == AurUpdateBootstrapDecisionState::Accepted);
    }
    const bool acquisition = item.recipe_acquisition_failure &&
                             item.recipe_acquisition_failure->reason == RecipeAcquisitionFailureReason::Cancelled;
    return !(item.cancellation && acquisition) && cancelled == (item.cancellation.has_value() || acquisition) &&
           (!item.cancellation || item.cancellation->reason == ConfirmationCancellationReason::ExplicitToken ||
            item.cancellation->reason == ConfirmationCancellationReason::EndOfInput);
}

// Shared structural rule for reducer and presentation. Only this pre-build
// review stop may retain the original execution owner and prior review facts.
inline bool has_consistent_closure_review_cancellation(const AurUpdateWorkItemExecutionResult& work_item) noexcept {
    if(work_item.status != AurUpdateWorkItemExecutionStatus::Cancelled || !work_item.devel_execution || !work_item.devel_execution->owner ||
       !work_item.cancellation || work_item.diagnostic || work_item.recipe_acquisition_failure) return false;
    const auto& snapshot = *work_item.devel_execution;
    const auto* review = snapshot.closure_review_failure ? &*snapshot.closure_review_failure : nullptr;
    return review && review->reason == PinnedClosureReviewFailureReason::Cancelled && review->cancellation == work_item.cancellation->reason &&
           !snapshot.complete && !snapshot.build_completed && !snapshot.projection_failed && !snapshot.required_review_decline &&
           !snapshot.artifact && !snapshot.operation && !snapshot.publication && !snapshot.receipt && !snapshot.proof && !snapshot.pacman_exit_status && !snapshot.cleanup &&
           !snapshot.recipe_acquisition_failure && work_item.production_outcome && snapshot.production_outcome &&
           *work_item.production_outcome == *snapshot.production_outcome &&
           work_item.production_outcome->build_outcome == ProductionSourceBuildCommandOutcome::NotAttempted &&
           work_item.production_outcome->install_outcome == ProductionSourceInstallOutcome::NotAttempted;
}

enum class AurUpdateInvocationExecutionPhase { WorkItems,
                                               BootstrapDecisions,
                                               BeforeCacheActivation,
                                               BeforeProviderTransaction };

struct AurUpdateSourceBuildExecutionResult {
    AurUpdateInvocationExecutionStatus status =
        AurUpdateInvocationExecutionStatus::Completed;
    std::vector<AurUpdateWorkItemExecutionResult> work_item_results;
    SelectedRepositoryProviderTransactionResult
        selected_repository_provider_transaction;

    AurUpdateInvocationExecutionPhase phase = AurUpdateInvocationExecutionPhase::WorkItems;

    std::optional<std::string> review_policy_diagnostic = std::nullopt;

    bool is_success() const noexcept;
    PackageStateChange package_state_change() const noexcept;
    bool changed_package_state() const noexcept;
    bool has_not_attempted_items() const noexcept;
    bool has_cleanup_failure() const noexcept;
    std::optional<std::size_t> stopped_work_item_index() const noexcept;
};

// Owned partial facts travel with the stop signal; callers must not resume mutation.
class AurUpdateExecutionCancelled final : public std::exception {
public:
    explicit AurUpdateExecutionCancelled(AurUpdateSourceBuildExecutionResult result) noexcept;
    const AurUpdateSourceBuildExecutionResult& result() const noexcept;
    AurUpdateSourceBuildExecutionResult release_result() && noexcept;
    const char* what() const noexcept override;

private:
    AurUpdateSourceBuildExecutionResult result_;
};

// Correlated preparation snapshotをone-shot capabilityとしてconsumeし、逐次実行する。
// preflight、BuildPlan、source preference、Pacman DBは再queryせず、最初のfailureで
// 後続をNotAttemptedのまま返す。
AurUpdateSourceBuildExecutionResult
execute_prepared_aur_update_source_build_invocation(
    PreparedAurUpdateSourceBuildInvocation invocation,
    const AppConfig& config);

#ifdef MOGUET_ENABLE_AUR_UPDATE_EXECUTION_RUNNER_TEST_HOOKS
#include <functional>
// Production-connected bootstrap fixtures may replace unrelated legacy work.
// The runner never applies this seam to a bootstrap work item.
using AurUpdateReviewFenceTestHook = std::function<void(AurUpdateInvocationExecutionPhase)>;
void set_aur_update_review_fence_test_hook(AurUpdateReviewFenceTestHook hook);
using AurUpdateNonBootstrapExecutionTestHook = std::function<std::optional<PackageBaseSourceBuildExecutionResult>(const ProductionSourceBuildWorkItem&)>;
void set_aur_update_non_bootstrap_execution_test_hook(AurUpdateNonBootstrapExecutionTestHook hook);
#endif
