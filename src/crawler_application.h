#pragma once

#include "github_client.h"
#include "repository_parser.h"
#include "repository_store.h"

#include <filesystem>
#include <vector>

class CrawlerApplication {
public:
    CrawlerApplication(const IGitHubClient& client,
                       const IRepositoryParser& parser,
                       const RepositoryStore& store);

    std::vector<Repository> run(
        const SearchOptions& options,
        const std::filesystem::path& output_path) const;

private:
    const IGitHubClient& client_;
    const IRepositoryParser& parser_;
    const RepositoryStore& store_;
};
