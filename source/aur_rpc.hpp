#pragma once

#include "aur_constraint_metadata.hpp"

#include <cstddef>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

enum class AurPackageMetadataOrigin { Rpc,
                                      EvaluatedRecipe };

// AUR package planner view. RPC is the default producer; an explicitly selected
// recipe consumer can supply fresh evaluation with a distinct origin. Semantic
// package source remains AUR in both cases.
// NOTE: メンバ名は AUR RPC JSON key と 1:1 で対応させるため PascalCase のまま維持する。
struct AurPackageInfo {
    std::string Name;
    std::string PackageBase;
    std::string Version;
    std::string Description;
    std::vector<std::string> Depends;
    std::vector<std::string> MakeDepends;
    std::vector<std::string> CheckDepends;
    std::vector<std::string> OptDepends;
    std::vector<std::string> Provides;
    std::vector<std::string> Conflicts;
    std::vector<std::string> Replaces;
    std::string Maintainer;
    std::optional<long long> OutOfDate;
    // Non-JSON Slice 4 projection populated once by the production RPC parser.
    std::optional<AurPackageConstraintMetadata> constraint_metadata;
    AurPackageMetadataOrigin metadata_origin = AurPackageMetadataOrigin::Rpc;
    bool recipe_architecture_supported = true;
};

// Invocation-local, evaluated child metadata. Never installed into AurClient's
// RPC cache; only explicit source-aware planners receive this input.
using AurRecipeMetadataSet = std::map<std::string, AurPackageInfo>;

// AUR RPC の parse/schema/semantic violation。transport failure や not-found と区別して伝播する。
class AurRpcResponseError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Explicit search failures are recoverable per term, but block pre-refresh.
class AurSearchResponseFailure final : public AurRpcResponseError {
public:
    using AurRpcResponseError::AurRpcResponseError;
};

// libcurl の global init/cleanup を 1 実行の寿命に束ねる RAII guard。
class CurlGlobal {
public:
    CurlGlobal();
    ~CurlGlobal();
};

// AUR RPC access をtyped queryへ閉じ込め、raw responseやJSON型をconsumerへ出さない。
class AurClient {
public:
    static std::vector<AurPackageInfo> search(const std::string& query);
    static std::vector<AurPackageInfo> search_strict(const std::string& query);
    static std::vector<std::string> search_names_by_provides(const std::string& provided_name);
    static std::vector<std::string> search_names_by_provides_strict(const std::string& provided_name);
    // Query failures throw; nullopt means a successful response with no package.
    // info retains legacy envelope tolerance; info_strict additionally validates
    // the complete RPC v5 envelope required by authoritative planners.
    static std::optional<AurPackageInfo> info(const std::string& pkg_name);
    static std::optional<AurPackageInfo> info_strict(const std::string& pkg_name);
    static std::map<std::string, AurPackageInfo> info_many(const std::vector<std::string>& pkg_names);
};

#ifdef MOGUET_ENABLE_AUR_RPC_TEST_HOOKS
void set_aur_rpc_write_append_failure_for_test(bool should_fail) noexcept;
void set_aur_rpc_encode_failure_package_for_test(
    const std::string& package_name);
void set_aur_rpc_encode_failure_search_query_for_test(
    const std::string& query);
std::size_t invoke_aur_rpc_write_callback_for_test(
    char* contents, std::size_t size, std::size_t nmemb,
    std::string& buffer) noexcept;
#endif
