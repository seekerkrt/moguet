#pragma once
#include "source_environment.hpp"
#include "source_package_identity.hpp"
#include <memory>
#include <optional>
#include <string>
class ReviewedSourceFatalStatePreflightSlot;
class ReviewedSourcePolicyWorkItem;
class DevelTrackingBootstrapTrial;
class AurUpgradePatchCandidate;
enum class UpgradePatchPolicy { Ignore,
                                Interactive };

// upgrade baselineの有無と、snapshot時点の未installを別状態として保持する。
struct SourceUpdateBaseline {
    std::optional<std::string> installed_version;
    bool operator==(const SourceUpdateBaseline&) const = default;
};

// authoritative snapshotの有無はrequest側のoptionalで表し、観測済みの未installと分ける。
struct SourceInstalledSnapshot {
    std::optional<std::string> installed_version;
    bool operator==(const SourceInstalledSnapshot&) const = default;
};

struct SourceBuildRequest {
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
    // Invocation preparation owns this read. Copies of a prepared work item
    // share one consumable snapshot rather than minting another observation.
    std::shared_ptr<ReviewedSourceFatalStatePreflightSlot>
        reviewed_state_preflight;
    // Selection intent only; S4 owns actual built identity.
    bool authoritative_devel_update = false;
    std::shared_ptr<const DevelTrackingBootstrapTrial> devel_tracking_bootstrap;
    // Current #564 ordinary update activation only; explicit/standalone routes keep their scope.
    bool ordinary_devel_package_base = false;
    std::shared_ptr<AurUpgradePatchCandidate> upgrade_patch;
    // Auto -S remains outside #650 capture. Suppresses only the additional
    // PKGBUILD byte reads; existing review/editor/build behavior is unchanged.
    bool suppress_review_recipe_edit_capture = false;
    std::shared_ptr<const ReviewedSourcePolicyWorkItem> review_policy_work_item = nullptr;
    bool operator==(const SourceBuildRequest&) const = default;
};
