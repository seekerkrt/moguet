#pragma once

#include "interactive_confirmation.hpp"
#include "reviewed_source_lifecycle.hpp"
#include "reviewed_source_presentation.hpp"
#include "reviewed_source_trusted_review.hpp"

#include <iosfwd>
#include <memory>
#include <variant>

// POLICY(#411): Slice 4A acceptance acknowledges only the reviewed upstream
// base commit. Invocation-local editor overlays are neither accepted build
// bytes nor authority to advance/invalidate historical reviewed state.

// Binds a lifecycle observation to the verified 3B provenance without
// permitting PackageBase/source/revision substitution.
class ReviewedSourceVerifiedLifecycleTarget final {
public:
    ReviewedSourceVerifiedLifecycleTarget() = delete;
    ReviewedSourceVerifiedLifecycleTarget(
        const ReviewedSourceVerifiedLifecycleTarget&) = delete;
    ReviewedSourceVerifiedLifecycleTarget(
        ReviewedSourceVerifiedLifecycleTarget&& other) noexcept;
    ReviewedSourceVerifiedLifecycleTarget& operator=(
        const ReviewedSourceVerifiedLifecycleTarget&) = delete;
    ReviewedSourceVerifiedLifecycleTarget& operator=(
        ReviewedSourceVerifiedLifecycleTarget&& other) noexcept;
    ~ReviewedSourceVerifiedLifecycleTarget();

    [[nodiscard]] bool valid() const noexcept;
    [[nodiscard]] const AurReviewedSourceReviewIdentity& identity()
        const;
    [[nodiscard]] const ReviewedSourceIntegrationLifecycle& lifecycle()
        const;
    [[nodiscard]] const ReviewedSourceVerifiedMaterializedReview&
    verified_review() const;
    [[nodiscard]] ReviewedSourceReviewReadiness readiness() const;
    [[nodiscard]] const ReviewedSourceExpectedStateObservation&
    expected_state_observation() const;

private:
    friend ReviewedSourceVerifiedLifecycleTarget
    bind_reviewed_source_verified_review_transition(
        ReviewedSourceReviewRequirement requirement,
        TrustedAurReviewedSourceReview trusted_review);

    ReviewedSourceVerifiedLifecycleTarget(
        ReviewedSourceReviewRequirement requirement,
        ReviewedSourceIntegrationLifecycle lifecycle,
        ReviewedSourceVerifiedMaterializedReview verified_review,
        ReviewedSourceReviewReadiness readiness);

    struct State;

    [[nodiscard]] const State& require_state() const;

    std::unique_ptr<State> state_;
};

// This capability exists only after the complete bounded 3B rendering was
// written and flushed successfully. The rendered string itself is not review
// acceptance authority.
class ReviewedSourcePolicyWorkItem;
class PresentedReviewedSourceTarget final {
public:
    PresentedReviewedSourceTarget() = delete;
    PresentedReviewedSourceTarget(
        const PresentedReviewedSourceTarget&) = delete;
    PresentedReviewedSourceTarget(
        PresentedReviewedSourceTarget&& other) noexcept;
    PresentedReviewedSourceTarget& operator=(
        const PresentedReviewedSourceTarget&) = delete;
    PresentedReviewedSourceTarget& operator=(
        PresentedReviewedSourceTarget&& other) noexcept;
    ~PresentedReviewedSourceTarget();

    [[nodiscard]] bool valid() const noexcept;
    [[nodiscard]] const AurReviewedSourceReviewIdentity& identity()
        const;
    [[nodiscard]] const ReviewedSourceIntegrationLifecycle& lifecycle()
        const;
    [[nodiscard]] const ReviewedSourceVerifiedMaterializedReview&
    verified_review() const;
    [[nodiscard]] ReviewedSourceReviewReadiness readiness() const;
    [[nodiscard]] const ReviewedSourceExpectedStateObservation&
    expected_state_observation() const;

private:
    friend PresentedReviewedSourceTarget
    present_reviewed_source_target_transition(
        ReviewedSourceVerifiedLifecycleTarget target,
        std::ostream& output);

    friend class ReviewedSourceProductionReview;
    // Keep control-block identity without extending the prepared work item's lifetime.
    std::weak_ptr<const ReviewedSourcePolicyWorkItem> policy_item_;
    explicit PresentedReviewedSourceTarget(
        ReviewedSourceVerifiedLifecycleTarget target);

    struct State;

    [[nodiscard]] const State& require_state() const;

    std::unique_ptr<State> state_;
};

// A receipt owns the exact presented target and its read-time predecessor.
// The production issuer is confined to the remote work-item execution path.
class ReviewedSourcePolicyAcceptance final {
public:
    ReviewedSourcePolicyAcceptance(const ReviewedSourcePolicyAcceptance&) = delete;
    ReviewedSourcePolicyAcceptance(ReviewedSourcePolicyAcceptance&&) noexcept = default;
    [[nodiscard]] bool valid() const noexcept {
        return this->target_.valid();
    }

private:
    friend class ReviewedSourceProductionReview;
    friend class AcceptedReviewedSourceTarget;
    ReviewedSourcePolicyAcceptance(PresentedReviewedSourceTarget target, ReviewedSourceAcceptanceOrigin origin)
        : target_(std::move(target)), origin_(origin) {
    }
    PresentedReviewedSourceTarget target_;
    ReviewedSourceAcceptanceOrigin origin_;
};

class AcceptedReviewedSourceTarget final {
public:
    AcceptedReviewedSourceTarget() = delete;
    AcceptedReviewedSourceTarget(
        const AcceptedReviewedSourceTarget&) = delete;
    AcceptedReviewedSourceTarget(
        AcceptedReviewedSourceTarget&& other) noexcept;
    AcceptedReviewedSourceTarget& operator=(
        const AcceptedReviewedSourceTarget&) = delete;
    AcceptedReviewedSourceTarget& operator=(
        AcceptedReviewedSourceTarget&& other) noexcept;
    ~AcceptedReviewedSourceTarget();

    [[nodiscard]] bool valid() const noexcept;
    [[nodiscard]] const AurReviewedSourceReviewIdentity& identity()
        const;
    [[nodiscard]] const SourceRevisionIdentity&
    reviewed_upstream_base_revision() const;
    [[nodiscard]] const ReviewedSourceIntegrationLifecycle& lifecycle()
        const;
    [[nodiscard]] const ReviewedSourceVerifiedMaterializedReview&
    verified_review() const;
    [[nodiscard]] ReviewedSourceReviewReadiness readiness() const;
    [[nodiscard]] const ReviewedSourceExpectedStateObservation&
    expected_state_observation() const;
    [[nodiscard]] ReviewedSourceAcceptanceOrigin acceptance_origin()
        const;

private:
    friend AcceptedReviewedSourceTarget
    accept_reviewed_source_target_transition(
        PresentedReviewedSourceTarget target,
        ExplicitConfirmationAcceptance confirmation);

    AcceptedReviewedSourceTarget(
        PresentedReviewedSourceTarget target,
        ExplicitConfirmationAcceptance confirmation);
    friend class ReviewedSourceProductionReview;
    friend AcceptedReviewedSourceTarget accept_reviewed_source_policy_transition(ReviewedSourcePolicyAcceptance);
    explicit AcceptedReviewedSourceTarget(ReviewedSourcePolicyAcceptance receipt);

#ifdef MOGUET_ENABLE_REVIEWED_SOURCE_ACCEPTANCE_TEST_HOOKS
    // Historical writer/codec fixtures exercise races independently of the production issuer.
    friend AcceptedReviewedSourceTarget accept_reviewed_source_policy_for_test(PresentedReviewedSourceTarget, ReviewedSourceAcceptanceOrigin);
    AcceptedReviewedSourceTarget(PresentedReviewedSourceTarget target, ReviewedSourceAcceptanceOrigin policy);
#endif

    struct State;

    [[nodiscard]] const State& require_state() const;

    std::unique_ptr<State> state_;
};

enum class ReviewedSourceCompatibilityBuildReason {
    NoDiff,
    NoConfirm,
    NonInteractiveInput,
    ExplicitReviewDecline,
    DefaultReviewDecline,
};

enum class ReviewedSourceReviewBypassReason {
    NoDiff,
    NoConfirm,
    NonInteractiveInput,
};

// Compatibility continuation deliberately drops verified/presented provenance
// and the expected store observation. It can never authorize state publication.
class ReviewedSourceCompatibilityBuildWithoutReview final {
public:
    ReviewedSourceCompatibilityBuildWithoutReview() = delete;
    ReviewedSourceCompatibilityBuildWithoutReview(
        const ReviewedSourceCompatibilityBuildWithoutReview&) = delete;
    ReviewedSourceCompatibilityBuildWithoutReview(
        ReviewedSourceCompatibilityBuildWithoutReview&&) noexcept =
        default;
    ReviewedSourceCompatibilityBuildWithoutReview& operator=(
        const ReviewedSourceCompatibilityBuildWithoutReview&) = delete;
    ReviewedSourceCompatibilityBuildWithoutReview& operator=(
        ReviewedSourceCompatibilityBuildWithoutReview&&) noexcept =
        default;
    ~ReviewedSourceCompatibilityBuildWithoutReview() = default;

    [[nodiscard]] const AurReviewedSourceReviewIdentity& identity()
        const noexcept;
    [[nodiscard]] ReviewedSourceCompatibilityBuildReason reason()
        const noexcept;

private:
    friend ReviewedSourceCompatibilityBuildWithoutReview
    reviewed_source_compatibility_from_explicit_confirmation(
        PresentedReviewedSourceTarget target,
        ExplicitConfirmationResult confirmation);
    friend ReviewedSourceCompatibilityBuildWithoutReview
    reviewed_source_compatibility_from_unsealed_confirmation(
        PresentedReviewedSourceTarget target,
        const ConfirmationResult& confirmation);
    friend ReviewedSourceCompatibilityBuildWithoutReview
    continue_reviewed_source_without_review(
        ReviewedSourceReviewRequirement requirement,
        ReviewedSourceReviewBypassReason reason);

    ReviewedSourceCompatibilityBuildWithoutReview(
        AurReviewedSourceReviewIdentity identity,
        ReviewedSourceCompatibilityBuildReason reason) noexcept;

    AurReviewedSourceReviewIdentity identity_;
    ReviewedSourceCompatibilityBuildReason reason_;
};

using ReviewedSourceVerifiedLifecycleResult = std::variant<
    ReviewedSourceVerifiedLifecycleTarget,
    ReviewedSourceOperationStop>;

using PresentedReviewedSourceTargetResult = std::variant<
    PresentedReviewedSourceTarget,
    ReviewedSourceOperationStop>;

using ReviewedSourceAcceptanceDisposition = std::variant<
    AcceptedReviewedSourceTarget,
    ReviewedSourceCompatibilityBuildWithoutReview,
    ReviewedSourceOperationStop>;

[[nodiscard]] ReviewedSourceAcceptanceDisposition decide_reviewed_source_acceptance(ReviewedSourcePolicyAcceptance receipt);
#ifdef MOGUET_ENABLE_REVIEWED_SOURCE_POLICY_INVOCATION_TEST_HOOKS
void set_reviewed_source_policy_presentation_hook_for_test(void (*hook)(PresentedReviewedSourceTarget&));
void set_reviewed_source_policy_receipt_hook_for_test(void (*hook)(ReviewedSourcePolicyAcceptance&));
#endif

struct AppConfig;
struct SourceBuildRequest;
struct ReviewedDevelSourceBuildIntent;
struct SourceBuildUpToDate;
struct SourceBuildUpdateStatusUnknownSkipped;
class PreparedSourceBuildNeedsBuild;
class ReviewedSourcePolicyWorkItem;
class ValidatedCacheRoot;
enum class SourceBuildUpdatePolicy;

// An executor-local issuer. No caller can obtain one from an AppConfig, a
// historical state or a grant copied from another prepared request.
class ReviewedSourceProductionReview final {
public:
    ReviewedSourceProductionReview(const ReviewedSourceProductionReview&) = delete;
    ReviewedSourceProductionReview& operator=(const ReviewedSourceProductionReview&) = delete;
    [[nodiscard]] bool matches_work_item(const SourceBuildRequest&, const AppConfig&,
                                         const ReviewedDevelSourceBuildIntent*) const;
    [[nodiscard]] PresentedReviewedSourceTargetResult present(ReviewedSourceVerifiedLifecycleTarget, std::ostream&);
    void bind_target(const AurReviewedSourceReviewIdentity&, const ReviewedSourceFatalStatePreflight&);
    [[nodiscard]] ReviewedSourceAcceptanceDisposition accept(PresentedReviewedSourceTarget, std::ostream&);

private:
    friend std::variant<SourceBuildUpToDate, SourceBuildUpdateStatusUnknownSkipped, PreparedSourceBuildNeedsBuild>
    prepare_source_build_for_execution(const SourceBuildRequest&, const std::string&, SourceBuildUpdatePolicy,
                                       const ValidatedCacheRoot&, const AppConfig&, const ReviewedDevelSourceBuildIntent*);
    explicit ReviewedSourceProductionReview(std::shared_ptr<const ReviewedSourcePolicyWorkItem> item) : item_(std::move(item)) {
    }
    std::shared_ptr<const ReviewedSourcePolicyWorkItem> item_;
    std::optional<AurReviewedSourceReviewIdentity> resolved_;
    std::optional<ReviewedSourceStateObservedRecord> predecessor_;
};

[[nodiscard]] ReviewedSourceVerifiedLifecycleResult
bind_reviewed_source_verified_review(
    ReviewedSourceReviewRequirement requirement,
    TrustedAurReviewedSourceReview trusted_review);

[[nodiscard]] PresentedReviewedSourceTargetResult
present_reviewed_source_target(
    ReviewedSourceVerifiedLifecycleTarget target,
    std::ostream& output);

[[nodiscard]] ReviewedSourceAcceptanceDisposition
decide_reviewed_source_acceptance(
    PresentedReviewedSourceTarget target,
    ExplicitConfirmationResult confirmation);

// Generic ConfirmationResult is deliberately non-authoritative. This overload
// preserves typed decline/skip/stop behavior but never accepts even a publicly
// constructed or relabelled ExplicitToken arm.
[[nodiscard]] ReviewedSourceAcceptanceDisposition
decide_reviewed_source_unsealed_confirmation(
    PresentedReviewedSourceTarget target,
    const ConfirmationResult& confirmation);

[[nodiscard]] ReviewedSourceCompatibilityBuildWithoutReview
continue_reviewed_source_without_review(
    ReviewedSourceReviewRequirement requirement,
    ReviewedSourceReviewBypassReason reason);

[[nodiscard]] ReviewedSourceOperationStop
stop_after_reviewed_source_materialization_failure(
    ReviewedSourceReviewRequirement requirement,
    const ReviewedSourceReviewFailure& failure) noexcept;

#ifdef MOGUET_ENABLE_REVIEWED_SOURCE_ACCEPTANCE_TEST_HOOKS
[[nodiscard]] AcceptedReviewedSourceTarget accept_reviewed_source_policy_for_test(
    PresentedReviewedSourceTarget target, ReviewedSourceAcceptanceOrigin policy);
#endif
