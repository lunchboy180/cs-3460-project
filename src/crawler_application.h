#pragma once

#include "github_client.h"
#include "repository_parser.h"
#include "repository_writer.h"
#include "report_writer.h"

#include <filesystem>
#include <vector>

class CrawlerApplication {
public:
    CrawlerApplication(const IGitHubClient& client,
                       const IRepositoryParser& parser,
                       const IRepositoryWriter& writer,
                       const IReportWriter& report_writer);

    std::vector<Repository> run(
        const SearchOptions& options,
        const std::filesystem::path& output_path,
        std::ostream& report_output) const;

private:
    const IGitHubClient& client_;
    const IRepositoryParser& parser_;
    const IRepositoryWriter& writer_;
    const IReportWriter& report_writer_;
};
