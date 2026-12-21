#include "aur_devel_update.hpp"
#include <cstdlib>
#include <fstream>
#ifdef MOGUET_ENABLE_REGISTERED_PATCH_PREFLIGHT_TEST_BARRIER
#include "system_source_upgrade.hpp"
#include <fcntl.h>
#include <unistd.h>
#include <iostream>
namespace {
bool g_registered_preparation_complete = false;
}
void observe_registered_execution_cache_for_test(const char* operation) {
    if(g_registered_preparation_complete) std::cout << "Fixture execution cache call: " << operation << '\n';
}
void observe_registered_patch_rejection_for_test(const SystemSourceUpgradeIssue& issue) {
    if(!std::getenv("MOGUET_TEST_REGISTERED_PATCH_PREFLIGHT_BARRIER")) return;
    if(issue.kind != SystemSourceUpgradeIssueKind::PreparedCorrelationInconsistent ||
       issue.impact != SystemSourceUpgradeIssueImpact::BlocksExecution || issue.phase != SystemSourceUpgradePhase::Preparation)
        throw std::logic_error("Unexpected registered patch rejection type.");
    std::cout << "Fixture observed prepared correlation rejection before execution.\n";
}
void await_registered_patch_execution_for_test() {
    if(!std::getenv("MOGUET_TEST_REGISTERED_PATCH_PREFLIGHT_BARRIER")) return;
    std::cout << ":: Prepared registered patch ready? [y/N] " << std::flush;
    std::string answer;
    if(!std::getline(std::cin, answer) || answer != "y") throw std::runtime_error("Fixture synchronization failed.");
    g_registered_preparation_complete = true;
    if(std::string_view(std::getenv("MOGUET_TEST_REGISTERED_PATCH_PREFLIGHT_BARRIER")) == "lose-tty") {
        const int empty = open("/dev/null", O_RDONLY | O_CLOEXEC);
        if(empty == -1 || dup2(empty, STDIN_FILENO) == -1 || close(empty) != 0) throw std::runtime_error("Fixture failed to replace stdin.");
    }
}
#endif
namespace {
void record_tracking_observation() {
    if(const char* path = std::getenv("MOGUET_TEST_COMMAND_LOG")) std::ofstream(path, std::ios::app) << "tracking observation\n";
}
} // namespace
namespace aur_devel_update_test_stub {
unsigned refinement_calls = 0;
unsigned registered_calls = 0;
void reset_registered_calls() {
    registered_calls = 0;
}
unsigned registered_call_count() {
    return registered_calls;
}
} // namespace aur_devel_update_test_stub
std::vector<AurDevelUpdateObservation> refine_aur_devel_updates(AurUpdatePlan& plan) {
    ++aur_devel_update_test_stub::refinement_calls;
    record_tracking_observation();
    const char* value = std::getenv("MOGUET_TEST_INSPECTION_SCENARIO");
    const std::string scenario = value ? value : "";
    if(!scenario.starts_with("foreign-authoritative-")) return {};
    for(auto& entry : plan.entries) {
        if(entry.classification != AurUpdateClassification::UpToDate) continue;
        entry.devel_assessment_origin = AurDevelAssessmentOrigin::CurrentObservation;
        entry.devel_assessment = scenario.ends_with("different") ? DevelUpdateAssessment::update_available() : scenario.ends_with("unknown")      ? DevelUpdateAssessment::unknown(DevelUnknownReason::RemoteObservationFailed)
                                                                                                           : scenario.ends_with("requires-check") ? DevelUpdateAssessment::requires_check(DevelRequiresCheckReason::ProvenanceMissing)
                                                                                                           : scenario.ends_with("unsupported")    ? DevelUpdateAssessment::unsupported(DevelUnsupportedReason::UnsupportedVcs)
                                                                                                                                                  : DevelUpdateAssessment::up_to_date();
    }
    return {};
}
AurUpdateQueryResult query_registered_aur_devel_update(const PackageBaseIdentity& base, const std::string& child, AurUpdateQueryPolicy policy) {
    ++aur_devel_update_test_stub::registered_calls;
    AurUpdateQueryResult result{make_aur_update_plan({AurUpdatePlanInput{child, "0-1", InstalledPackageReason::Explicit, AurUpdateRemotePackage{child, base.package_base(), "0-1", AurVersionRelation::SameAsInstalled}}}), {}, {}};
    if(const char* value = std::getenv("MOGUET_TEST_REGISTERED_DEVEL_STATE")) {
        const std::string state = value;
        AurUpdateMetadataResult metadata = AurUpdateRemotePackage{child, base.package_base(), "0-1", AurVersionRelation::SameAsInstalled};
        if(state == "version-comparison-unavailable")
            metadata = AurUpdateRemotePackage{child, base.package_base(), "0-1", AurVersionRelation::Unavailable};
        else if(state == "non-aur-foreign")
            metadata = AurUpdateMetadataNotFound{};
        else if(state == "metadata-unavailable") {
            metadata = AurUpdateMetadataUnavailable{};
            result.recoverable_failures.push_back({{child}, "registered fixture RPC transport failed"});
        }
        result.plan = make_aur_update_plan({AurUpdatePlanInput{child, "0-1", InstalledPackageReason::Explicit, std::move(metadata)}});
    }
    if(policy == AurUpdateQueryPolicy::VersionOnly) {
        result.plan.entries.front().devel_assessment_origin = AurDevelAssessmentOrigin::DisabledByPolicy;
        return result;
    }
    if(result.plan.entries.front().classification != AurUpdateClassification::UpToDate) return result;
    record_tracking_observation();
    if(const char* value = std::getenv("MOGUET_TEST_REGISTERED_DEVEL_STATE")) {
        const std::string state = value;
        auto& entry = result.plan.entries.front();
        entry.devel_assessment_origin = AurDevelAssessmentOrigin::CurrentObservation;
        entry.devel_assessment = state == "different" ? DevelUpdateAssessment::update_available() : state == "unknown"   ? DevelUpdateAssessment::unknown(DevelUnknownReason::RemoteObservationFailed)
                                                                                                : state == "check"       ? DevelUpdateAssessment::requires_check(DevelRequiresCheckReason::ProvenanceMissing)
                                                                                                : state == "unsupported" ? DevelUpdateAssessment::unsupported(DevelUnsupportedReason::UnsupportedVcs)
                                                                                                                         : DevelUpdateAssessment::up_to_date();
    }
    return result;
}

std::vector<RegisteredAurDevelObservation> observe_registered_aur_devel_updates(const SystemSourceUpgradeProjectionAuthority&, AurUpdateQueryPolicy) {
    return {};
}

void observe_aur_devel_bootstrap_candidates(AurUpdateQueryResult&, const AppConfig&) {
    // No source/installed authority in this legacy-only query fixture.
}
AurDevelUpdateContextObservation observe_aur_devel_update_context() {
    return {};
}

bool revalidate_devel_tracking_bootstrap(const DevelTrackingBootstrapTrial&) {
    throw std::logic_error("Legacy query fixture has no bootstrap observation authority.");
}
