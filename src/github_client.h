#pragma once

#include "github_types.h"

#include <stdexcept>
#include <string>
#include <vector>

class GitHubError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class IGitHubClient {
public:
    virtual ~IGitHubClient() = default;
    virtual std::vector<std::string> search_pages(
        const SearchOptions& options) const = 0;
};

class GitHubClient : public IGitHubClient {
public:
    std::vector<std::string> search_pages(
        const SearchOptions& options) const override;
};