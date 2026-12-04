#pragma once

#include "reviewed_devel_source_build_execution_authority.hpp"
#include "devel_build_provenance_publication.hpp"
#include "evaluated_devel_source_build.hpp"
#include "source_build_request.hpp"
#include "separated_package_base_source_build.hpp"
#include "invocation_owned_recipe_acquisition.hpp"
#include "pinned_submodule_workspace.hpp"

#include "presentation_detail.hpp"

#include <memory>

enum class ReviewedProductionExecutionChoice { Legacy,
                                               AuthoritativeDevel };

// Ordinary execution intent, never planning OIDs or an assessment capability.
// Existing provider/dependency preparation remains the future caller's owner.
class RemoteAurCleanupCandidateCollector;
struct AppConfig;
// This narrow marker proves which executor selected the work item. It never
// authorizes dependency cleanup or any package transaction.
class ReviewedSourceCleanupWorkItem final {
public:
    ReviewedSourceCleanupWorkItem(const ReviewedSourceCleanupWorkItem&) = delete;
    bool matches(const SourceBuildRequest& request) const noexcept {
        return this->request_ == &request;
    }

private:
    friend PackageBaseSourceBuildExecutionResult execute_source_build_package_base_with_cleanup_authority(
        const SourceBuildRequest&, const std::vector<RequiredPackageArtifactTarget>&, const ValidatedCacheRoot&,
        const PacmanDatabasePaths&, const AppConfig&, RemoteAurCleanupCandidateCollector&, std::size_t);
    explicit ReviewedSourceCleanupWorkItem(const SourceBuildRequest& request) : request_(&request) {
    }
    const SourceBuildRequest* request_;
};

struct ReviewedDevelSourceBuildIntent {
    SourceBuildRequest request;
    std::vector<RequiredPackageArtifactTarget> required_targets;
    PacmanDatabasePaths database_paths;
    bool rm_deps = false;
    ArtifactInstallExecutionOptions execution_options;
    const ReviewedSourceCleanupWorkItem* cleanup_work_item = nullptr;
};

enum class ReviewedDevelSourceBuildStage {
    Intent,
    Context,
    RecipeCleanup,
    Environment,
    Build,
    ArtifactCorrelation,
    InstallPolicy,
    Transport,
    Publication,
    Finished,
};

enum class ReviewedDevelSourceBuildIssue {
    InvalidPin,
    ManualAcceptanceRequired,
    CheckoutMismatch,
    IdentityMismatch,
    UnsupportedChoice,
    UnsupportedCardinality,
    EditorOverlay,
    NeededRequested,
    DependencyCleanupRequested,
    UpdateSelectionRequired,
    InvalidInstallReason,
    ContextFailure,
    RecipeCleanupFailure,
    BuildFailure,
    ArtifactMismatch,
    DatabaseWorldUnavailable,
    DatabaseWorldMismatch,
    InstallPolicyFailure,
    VersionGuardFailure,
    InstallReasonUnsupported,
    InvalidFinalization,
    ResourceFailure,
    InternalFailure,
};

struct ReviewedDevelSourceBuildRejected {
    ReviewedDevelSourceBuildIssue issue;
};

struct ReviewedDevelSourceBuildExecutionState;

// A single owned typed pin, chosen before ProductionArtifactSourceTree erases
// its legacy lifetime. No raw provenance/path/void-pointer constructor.
class PreparedReviewedDevelSourceBuildExecution final {
public:
    PreparedReviewedDevelSourceBuildExecution() = delete;
    PreparedReviewedDevelSourceBuildExecution(const PreparedReviewedDevelSourceBuildExecution&) = delete;
    PreparedReviewedDevelSourceBuildExecution& operator=(const PreparedReviewedDevelSourceBuildExecution&) = delete;
    PreparedReviewedDevelSourceBuildExecution(PreparedReviewedDevelSourceBuildExecution&&) noexcept;
    PreparedReviewedDevelSourceBuildExecution& operator=(PreparedReviewedDevelSourceBuildExecution&&) = delete;
    ~PreparedReviewedDevelSourceBuildExecution() noexcept;
    [[nodiscard]] bool valid() const noexcept;

private:
    friend class ReviewedDevelSourceBuildExecutionAuthority;
    explicit PreparedReviewedDevelSourceBuildExecution(std::unique_ptr<ReviewedDevelSourceBuildExecutionState>) noexcept;
    std::unique_ptr<ReviewedDevelSourceBuildExecutionState> state_;
};

// Owns the live S6 -> S5 -> S4 chain, including failure/Unknown. Finished is
// a pipeline boundary, not an all-success claim. No extraction/retry API.
class ReviewedDevelSourceBuildExecutionResult final {
public:
    ReviewedDevelSourceBuildExecutionResult() = delete;
    ReviewedDevelSourceBuildExecutionResult(const ReviewedDevelSourceBuildExecutionResult&) = delete;
    ReviewedDevelSourceBuildExecutionResult& operator=(const ReviewedDevelSourceBuildExecutionResult&) = delete;
    ReviewedDevelSourceBuildExecutionResult(ReviewedDevelSourceBuildExecutionResult&&) noexcept;
    ReviewedDevelSourceBuildExecutionResult& operator=(ReviewedDevelSourceBuildExecutionResult&&) = delete;
    ~ReviewedDevelSourceBuildExecutionResult() noexcept;
    [[nodiscard]] bool valid() const noexcept;
    [[nodiscard]] ReviewedDevelSourceBuildStage stage() const;
    [[nodiscard]] std::optional<ReviewedDevelSourceBuildIssue> issue() const;
    // True only after a complete S4 proof, not a generic makepkg exit-status claim.
    [[nodiscard]] bool build_completed() const;
    // Diagnostic only; never a cleanup/reopen authority.
    [[nodiscard]] const std::filesystem::path& owned_root() const;
    [[nodiscard]] const ProductionSourceBuildProvenance& source_provenance() const;
    [[nodiscard]] const InvocationOwnedSourceBuildContextFailure* context_failure() const;
    [[nodiscard]] const RecipeAcquisitionFailure* recipe_acquisition_failure() const;
    [[nodiscard]] const EvaluatedDevelSourceBuildFailure* build_failure() const;
    [[nodiscard]] const PinnedClosureFailure* closure_failure() const;
    [[nodiscard]] const PinnedClosureReviewFailure* closure_review_failure() const;
    [[nodiscard]] const InstalledDatabaseWorldResult* database_world() const;
    [[nodiscard]] const InstalledPackageQueryResult* install_policy_observation() const;
    [[nodiscard]] std::optional<InstallReasonDirective> install_reason_directive() const;
    [[nodiscard]] const AutomaticAurVersionGuardFailure* version_guard_failure() const;
    [[nodiscard]] const InvocationOwnedSourceBuildContextCleanupResult* build_cleanup() const;
    [[nodiscard]] const DevelBuildProvenancePublicationResult* publication() const;

private:
    friend class ReviewedDevelSourceBuildExecutionAuthority;
    explicit ReviewedDevelSourceBuildExecutionResult(std::unique_ptr<ReviewedDevelSourceBuildExecutionState>) noexcept;
    const ReviewedDevelSourceBuildExecutionState& require_state() const;
    std::unique_ptr<ReviewedDevelSourceBuildExecutionState> state_;
};

// The normal 7-D owner selects this at finalize_aur_checkout_authority's typed
// pin boundary, before legacy lifetime erasure. Rejection never automatically
// chooses the other arm.
// Bootstrap requires its matching acquisition. On successful preparation this
// owner is moved into the state; the pointer itself is never retained. Other
// routes pass nullptr. Rejection/exception leaves acquisition with the caller.
[[nodiscard]] ReviewedProductionSourceExecution prepare_reviewed_production_source_execution(
    ReviewedProductionExecutionChoice choice, ValidatedCachePath checkout, PinnedReviewedSourceBuild reviewed,
    ProductionReviewedSourceOutcome reviewed_outcome,
    std::optional<ReviewedSourceAbnormalStateReason> abnormal_state_reason,
    const ReviewedDevelSourceBuildIntent& intent,
    InvocationOwnedRecipeAcquisition* acquisition = nullptr);

// Nullopt only for moved-from input. Valid input consumes its one prepared
// state before any context/build side effect. No legacy fallback on failure.
// Presentation policy is borrowed for this invocation, never retained in the
// ordinary intent, prepared authority or execution result.
[[nodiscard]] std::optional<ReviewedDevelSourceBuildExecutionResult> execute_reviewed_devel_source_build(
    PreparedReviewedDevelSourceBuildExecution prepared, PresentationDetail presentation_detail) noexcept;

// Distinct live result arm for future normal-owner orchestration. The legacy
// result's private construction and publication-free meaning are unchanged.
using ReviewedProductionSourceExecutionResult = std::variant<
    PackageBaseSourceBuildExecutionResult, ReviewedDevelSourceBuildExecutionResult>;

#ifdef MOGUET_ENABLE_REVIEWED_DEVEL_SOURCE_BUILD_EXECUTION_TEST_HOOKS
struct ReviewedDevelSourceBuildExecutionTestHooks {
    std::function<void(ReviewedDevelSourceBuildStage, const EvaluatedDevelSourceBuildProof*)> before_stage;
    // Uses the existing S5 test entry; cannot inject a raw completed product.
    std::optional<std::string> exact_transaction_token;
    std::function<void(PresentationDetail)> before_execution;
};
void set_reviewed_devel_source_build_execution_test_hooks(ReviewedDevelSourceBuildExecutionTestHooks hooks);
#endif
