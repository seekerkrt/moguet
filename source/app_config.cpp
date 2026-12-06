#include "app_config.hpp"

#include <cstdlib>
#include <string>
#include <utility>

namespace {

// POLICY(#65): editor selection stays environment-owned and is snapshotted
// once with the other invocation settings.
std::string resolve_editor_from_environment() {
    const char* visual = std::getenv("VISUAL");
    if(visual != nullptr && visual[0] != '\0') return visual;

    const char* editor = std::getenv("EDITOR");
    if(editor != nullptr && editor[0] != '\0') return editor;

    return "nano";
}

} // namespace

AppConfig make_app_config(
    UserConfig final_user_config, bool no_confirm, bool rm_deps,
    PresentationDetail presentation_detail) {
    // A missing cwd must not abort unrelated CLI operations. Only an explicit
    // save uses this snapshot and fails closed if resolution was unavailable.
    std::error_code cwd_error;
    auto command_start_directory = std::filesystem::current_path(cwd_error);
    AppConfig config;
    config.user_config = std::move(final_user_config);
    config.no_confirm = no_confirm;
    config.rm_deps = rm_deps;
    config.editor = resolve_editor_from_environment();
    config.provider_selection = make_provider_selection_session(no_confirm);
    config.presentation_detail = presentation_detail;
    config.command_start_directory = std::move(command_start_directory);
    return config;
}

ProviderSelectionCallback provider_selection_callback(const AppConfig& config) {
    if(!config.provider_selection) return {};

    std::shared_ptr<ProviderSelectionSession> session = config.provider_selection;
    ProviderCandidatePresenter presenter =
        config.provider_candidate_presenter_factory
            ? config.provider_candidate_presenter_factory(config.presentation_detail)
            : make_default_provider_candidate_presenter(config.presentation_detail);
    return [session = std::move(session), presenter = std::move(presenter)](
               const std::string& dependency,
               const std::vector<ProvidedDependency>& candidates) {
        return session->select_provider_set(dependency, candidates, presenter);
    };
}
