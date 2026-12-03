#include "crawler_application.h"

CrawlerApplication::CrawlerApplication(const IGitHubClient& client,
                                       const IRepositoryParser& parser,
                                       const RepositoryStore& store)
    : client_(client), parser_(parser), store_(store) {}

std::vector<Repository> CrawlerApplication::run(
    const SearchOptions& options,
    const std::filesystem::path& output_path) const {
    const auto repositories = parser_.parse(client_.search_pages(options));
    store_.save(repositories, output_path.string());
    return repositories;
}
