#pragma once

#include "dependency_provider.hpp"
#include "package_constraint_metadata.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <variant>
#include <vector>

// strict repository readで、confirmed absenceとmetadata read failureを分離する。
enum class RepositoryMetadataFailureKind {
    ConfigurationUnavailable,
    ConfigurationMalformed,
    SyncDatabaseUnavailable,
    SyncDatabaseMalformed,
    InstallationDisabled
};

struct RepositoryMetadataFailure {
    RepositoryMetadataFailureKind kind;
    std::optional<std::string> repository_name;
    std::string diagnostic;
    std::optional<std::vector<std::string>> configured_repository_order =
        std::nullopt;

    bool operator==(const RepositoryMetadataFailure&) const = default;
};

struct RepositoryPackagePresent {
    std::string repository_name;
    std::size_t configured_order = 0;
    std::string package_name;
    std::string package_base;
    std::optional<ObservedVersion> package_version = std::nullopt;
    std::optional<std::vector<std::string>> configured_repository_order =
        std::nullopt;
    std::vector<RepositoryProviderCapability> provides = {};
    // Preserve the strict observation through BuildPlan for cleanup identity.
    std::optional<std::string> architecture = std::nullopt;

    bool operator==(const RepositoryPackagePresent&) const = default;
};

struct RepositoryPackageNotFound {
    std::optional<std::vector<std::string>> configured_repository_order =
        std::nullopt;

    bool operator==(const RepositoryPackageNotFound&) const = default;
};

using StrictRepositoryPackageQueryResult = std::variant<
    RepositoryPackagePresent,
    RepositoryPackageNotFound,
    RepositoryMetadataFailure>;

struct RepositoryProviderQuerySnapshot {
    std::vector<ProvidedDependency> candidates;
    std::vector<RepositoryMetadataFailure> source_failures;
    std::optional<std::vector<std::string>> configured_repository_order =
        std::nullopt;
    std::vector<RepositoryExactPackage> observed_packages = {};

    [[nodiscard]] bool is_complete() const noexcept {
        return source_failures.empty();
    }
};

using StrictRepositoryProvidersQueryResult = std::variant<
    RepositoryProviderQuerySnapshot,
    RepositoryMetadataFailure>;

// Dependency selection checks Install usage without changing inventory/root queries.
StrictRepositoryPackageQueryResult query_repository_dependency_strict(const std::string& package_name);
StrictRepositoryPackageQueryResult query_repository_package_strict(
    const std::string& package_name);
// Reuses one already-resolved read-only repository configuration. The result
// remains repository metadata evidence and is not a pacman transaction target.
StrictRepositoryPackageQueryResult query_repository_package_strict(
    const PacmanRepositoryConfiguration& configuration,
    const std::string& package_name);
StrictRepositoryProvidersQueryResult query_repository_providers_strict(
    const std::string& dependency_name);
InstalledExactPackageObservationResult query_installed_exact_package_strict(
    const std::string& package_name);
