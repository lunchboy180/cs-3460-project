#include "command_line_parser.h"
#include "crawler_application.h"
#include "exporter.h"
#include "github_client.h"
#include "repository_analyzer.h"
#include "repository_parser.h"
#include "repository_store.h"
#include "repository_source.h"

#include <exception>
#include <filesystem>
#include <iostream>
#include <stdexcept>

namespace {
int run_crawl(const SearchOptions& options) {
    GitHubClient client;
    RepositoryParser parser;
    RepositoryStore store;
    const CrawlerApplication application(client, parser, store);
    const auto repositories = application.run(options, "repositories.json");
    store.print(repositories);
    std::cout << "Collected " << repositories.size() << " repositories for query \""
              << options.query << "\"." << std::endl;
    return 0;
}

int run_analysis(const AnalysisOptions& options) {
    const std::filesystem::path input_path = "repositories.json";
    const std::filesystem::path output_path = "selected.json";
    const JsonRepositorySource source;
    const auto repositories = source.load(input_path);
    const RepositoryAnalyzer analyzer;
    const auto selected = analyzer.select(repositories, options);
    std::cout << "Dataset: " << input_path.string() << '\n';
    std::cout << "Repositories loaded: " << repositories.size() << '\n';
    std::cout << "Filter: stars >= " << options.min_stars << '\n';
    std::cout << "Language: " << (options.language.empty() ? "any" : options.language) << '\n';
    std::cout << "Sort: " << options.sort_key << " (descending)\n";
    std::cout << "Top N: " << options.top_n << '\n';
    export_repositories(selected, output_path);
    report_repositories(selected, output_path);
    return 0;
}
}

int main(int argc, char* argv[]) {
    try {
        const CommandLineParser parser;
        const auto command = parser.parse(argc, argv);
        if (command.help) {
            std::cout << parser.help_text();
            return 0;
        }
        return command.crawl ? run_crawl(command.search) : run_analysis(command.analysis);
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << std::endl;
        return 1;
    }
}
