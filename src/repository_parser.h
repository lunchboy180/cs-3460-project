#pragma once

#include "github_types.h"

#include <stdexcept>
#include <string>
#include <vector>

class RepositoryParseError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class IRepositoryParser {
public:
    virtual ~IRepositoryParser() = default;
    virtual std::vector<Repository> parse(
        const std::vector<std::string>& bodies) const = 0;
};

class RepositoryParser : public IRepositoryParser {
public:
    std::vector<Repository> parse(
        const std::vector<std::string>& bodies) const override;
};