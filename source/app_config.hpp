#pragma once

#include "dependency_plan.hpp"
#include "presentation_detail.hpp"
#include "provider_selection.hpp"
#include "user_config.hpp"

#include <memory>
#include <filesystem>
#include <string>
#include <unistd.h>

struct AppConfig;
// A live invocation owns the opt-in. Configuration copies used by the same
// command retain its identity; an independently composed command cannot match.
class ReviewedSourcePolicyInvocation final {
public:
    enum class Origin { BuiltIn,
                        CommandLine,
                        Configuration };
    ReviewedSourcePolicyInvocation(const ReviewedSourcePolicyInvocation&) = delete;
    [[nodiscard]] bool enabled() const noexcept {
        return this->enabled_;
    }
    [[nodiscard]] const std::string& conflict() const noexcept {
        return this->conflict_;
    }
    [[nodiscard]] Origin origin() const noexcept {
        return this->origin_;
    }

private:
    explicit ReviewedSourcePolicyInvocation(Origin origin, bool enabled, std::string conflict = {}) : origin_(origin), enabled_(enabled), conflict_(std::move(conflict)) {
    }
    friend int run_moguet(int, char**);
#ifdef MOGUET_ENABLE_REVIEWED_SOURCE_POLICY_INVOCATION_TEST_HOOKS
    friend void configure_reviewed_source_policy_for_test(AppConfig&, Origin);
#endif
    Origin origin_;
    bool enabled_;
    std::string conflict_;
};

// typed user configとinvocation-only optionを1回の実行で参照する境界。
struct AppConfig {
    UserConfig user_config;
    bool no_confirm = false;
    bool rm_deps = false;
    std::string editor = "nano";
    std::shared_ptr<ProviderSelectionSession> provider_selection;
    ProviderCandidatePresenterFactory provider_candidate_presenter_factory;
    PresentationDetail presentation_detail = PresentationDetail::Normal;
    // Fixed before any checkout WorkDirGuard; save destinations resolve here.
    std::filesystem::path command_start_directory;
    [[nodiscard]] std::shared_ptr<const ReviewedSourcePolicyInvocation> reviewed_source_policy() const noexcept {
        return this->reviewed_source_policy_ && this->reviewed_source_policy_->enabled() ? this->reviewed_source_policy_ : nullptr;
    }
    [[nodiscard]] const std::shared_ptr<const ReviewedSourcePolicyInvocation>& review_policy_invocation() const noexcept {
        return this->reviewed_source_policy_;
    }

    [[nodiscard]] bool matches_review_policy_invocation(const std::shared_ptr<const ReviewedSourcePolicyInvocation>& owner) const noexcept {
        return this->reviewed_source_policy_ == owner &&
               (!this->reviewed_source_policy() || (!this->no_confirm && this->user_config.review.diff == ReviewPolicy::Prompt));
    }

    [[nodiscard]] bool has_interactive_recipe_review() const noexcept {
        return !this->no_confirm && this->user_config.review.diff == ReviewPolicy::Prompt && isatty(STDIN_FILENO) == 1;
    }

    [[nodiscard]] bool has_explicit_review_policy() const noexcept {
        return this->reviewed_source_policy_ && this->reviewed_source_policy_->origin() == ReviewedSourcePolicyInvocation::Origin::CommandLine;
    }

private:
    friend int run_moguet(int, char**);
#ifdef MOGUET_ENABLE_REVIEWED_SOURCE_POLICY_INVOCATION_TEST_HOOKS
    friend void configure_reviewed_source_policy_for_test(AppConfig&, ReviewedSourcePolicyInvocation::Origin);
#endif
    std::shared_ptr<const ReviewedSourcePolicyInvocation> reviewed_source_policy_;
};

// load / composition済みのfinal configをproduction consumer向けに一度だけ束ねる。
AppConfig make_app_config(
    UserConfig final_user_config, bool no_confirm, bool rm_deps,
    PresentationDetail presentation_detail = PresentationDetail::Normal);

// null sessionをempty callbackへ畳み、consumerへownership判定を漏らさない。
ProviderSelectionCallback provider_selection_callback(const AppConfig& config);
