#pragma once

#include "github_types.h"

#include <filesystem>
#include <stdexcept>
#include <vector>

class RepositorySourceError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class IRepositorySource {
public:
    virtual ~IRepositorySource() = default;
    virtual std::vector<Repository> load(
        const std::filesystem::path& path) const = 0;
};

class JsonRepositorySource : public IRepositorySource {
public:
    std::vector<Repository> load(
        const std::filesystem::path& path) const override;
};
