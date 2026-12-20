#pragma once

#include "cli_routing.hpp"
#include "local_source_root.hpp"
#include "local_source_workspace.hpp"
#include "source_preference.hpp"
#include "source_install.hpp"

#include <string>
#include <optional>
#include <utility>
#include <vector>

struct AppConfig;

// Pre-log route preparationでlexical CLI requestとdescriptor-first local
// root inspectionを束ねる。missing/unsafe pathはstate/cache作成前に停止する。
struct PreparedLocalSourceBuildRoute {
    LocalSourceBuildInvocation invocation;
    LocalSourceRoot source_root;
};

struct RemoteSourceBuildInvocation {
    std::string package_name;
    SourceBuildEnvironment source_environment;
    bool use_source_preference = false;
    std::optional<PreparedSourcePreferenceContents> source_preference_to_save;

private:
    // Only the CLI can attach its pre-log classification to this very request.
    friend int run_moguet(int, char**);
    friend int cmd_build(RemoteSourceBuildInvocation, const AppConfig&);
    std::optional<SourcePolicyRootClassification> classified_source_;
};

PreparedLocalSourceBuildRoute prepare_local_source_build_route(
    LocalSourceBuildInvocation invocation,
    const AppConfig& config);

void require_executable_local_source_build_route(
    const PreparedLocalSourceBuildRoute& route);

RemoteSourceBuildInvocation require_remote_source_build_invocation(
    const ParsedCliArguments& parsed);

std::string local_source_workspace_failure_diagnostic(
    const LocalSourceWorkspaceFailure& failure);

int cmd_build_local(
    PreparedLocalSourceBuildRoute route,
    const AppConfig& config);

// Closed public patch lifecycle, dispatched before default state-log creation.
int cmd_patch_association(const ParsedCliArguments& parsed, const AppConfig& config);

int cmd_build(
    RemoteSourceBuildInvocation invocation,
    const AppConfig& config);

int cmd_add_src(const std::vector<std::string>& args);

int cmd_edit_src(
    const std::vector<std::string>& targets,
    const AppConfig& config);

void cmd_list_src();

int cmd_del_src(const std::vector<std::string>& targets);

void cmd_revert(
    const std::vector<std::string>& targets,
    const AppConfig& config);

// Check before default log creation and again at cleanup boundaries.
void require_separate_clean_paths();
int cmd_clean(const AppConfig& config);

int cmd_upgrade(const AppConfig& config);
