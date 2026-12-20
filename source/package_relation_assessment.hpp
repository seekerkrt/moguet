#pragma once

#include "package_relation_observation.hpp"

#include <memory>
#include <optional>
#include <utility>
#include <vector>

enum class PackageRelationAssessmentKind {
    DeclaredRelation,
    ConfirmedInstalledConflict,
    ConfirmedPlannedTargetConflict,
    PotentialReplacement,
    ConfirmedNoMatchingCurrentOrPlannedTarget,
    Unknown,
    Invalid
};

// All rows for one declaration keep the same immutable observation.
// Copy even on move so every snapshot keeps its non-null invariant.
class RelationEvidenceSnapshot final {
public:
    RelationEvidenceSnapshot(PackageRelationMatchingEvidence evidence)
        : evidence_(std::make_shared<const PackageRelationMatchingEvidence>(
              std::move(evidence))) {
    }
    RelationEvidenceSnapshot(const RelationEvidenceSnapshot&) noexcept = default;
    RelationEvidenceSnapshot& operator=(const RelationEvidenceSnapshot&) noexcept = default;

    [[nodiscard]] const PackageRelationMatchingEvidence& value() const& noexcept {
        return *this->evidence_;
    }
    const PackageRelationMatchingEvidence& value() const&& = delete;

    bool operator==(const RelationEvidenceSnapshot& other) const {
        return this->value() == other.value();
    }

private:
    std::shared_ptr<const PackageRelationMatchingEvidence> evidence_;
};

// One declaration may produce several assessments. In particular, confirmed
// targets and partial/invalid observation evidence coexist instead of being
// reduced to a priority enum. All values are owned snapshots; no libalpm
// pointer crosses this boundary.
struct PackageRelationAssessment {
    DeclaredPackageRelation declaration;
    PackageRelationAssessmentKind kind;
    PackageRelationObservedPackage declaring_package;
    RelationEvidenceSnapshot active_evidence;
    std::optional<RelationEvidenceSnapshot>
        repository_context_evidence;
    std::optional<PackageRelationMatchEvidence> attributed_package_evidence;
    std::optional<PackageRelationObservationFailure>
        attributed_observation_failure;

    bool operator==(const PackageRelationAssessment&) const = default;
};

// Installed and PlannedTarget observations are the only active/current
// authority. RepositoryCandidate observations are retained as context but can
// neither create an active relation nor prevent a complete active NoMatch.
std::vector<PackageRelationAssessment> assess_package_relations(
    const PackageRelationObservationSet& installed_observations,
    const std::vector<PlannedPackageRelationObservation>&
        planned_observations,
    const std::optional<PackageRelationObservationSet>&
        repository_context = std::nullopt);
