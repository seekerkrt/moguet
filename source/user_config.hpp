#pragma once

#include <cstdint>
#include <filesystem>
#include <stdexcept>

enum class ReviewPolicy {
    Prompt,
    Skip,
};

enum class BuildMode {
    Normal,
    Rebuild,
    Clean,
};

struct ReviewConfig {
    ReviewPolicy pkgbuild = ReviewPolicy::Prompt;
    ReviewPolicy diff = ReviewPolicy::Prompt;
    bool auto_accept_upstream = false;
    bool has_auto_accept_upstream_setting = false;
};

struct BuildConfig {
    BuildMode mode = BuildMode::Normal;
};

struct UpdatesConfig {
    bool devel = false;
};

struct UserConfig {
    std::int64_t schema_version = 1;
    ReviewConfig review;
    BuildConfig build;
    UpdatesConfig updates;
};

class UserConfigError final : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Missing fileだけはbuilt-in defaultを返す。既存entryのIO/schema failureは例外にする。
UserConfig load_user_config(const std::filesystem::path& config_path);
