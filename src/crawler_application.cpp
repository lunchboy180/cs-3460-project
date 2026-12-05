#include "crawler_application.h"

CrawlerApplication::CrawlerApplication(const IGitHubClient& client,
                                       const IRepositoryParser& parser,
                                       const IRepositoryWriter& writer,
                                       const IReportWriter& report_writer)
    : client_(client), parser_(parser), writer_(writer),
      report_writer_(report_writer) {}

std::vector<Repository> CrawlerApplication::run(
    const SearchOptions& options,
    const std::filesystem::path& output_path,
    std::ostream& report_output) const {
    const auto repositories = parser_.parse(client_.search_pages(options));
    writer_.save(repositories, output_path);
    report_writer_.write(repositories, report_output);
    return repositories;
}
