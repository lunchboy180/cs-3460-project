#include "analysis_application.h"
#include "command_line_parser.h"
#include "console_report_writer.h"
#include "crawler_application.h"
#include "github_client.h"
#include "repository_analyzer.h"
#include "repository_parser.h"
#include "repository_store.h"
#include "repository_source.h"

#include <exception>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>

namespace {
int run_crawl(const SearchOptions& options) {
    GitHubClient client;
    RepositoryParser parser;
    RepositoryStore store;
    ConsoleReportWriter report_writer;
    const CrawlerApplication application(client, parser, store, report_writer);
    const auto repositories = application.run(options, "repositories.json", std::cout);
    std::cout << "Collected " << repositories.size() << " repositories for query \""
              << options.query << "\"." << std::endl;
    return 0;
}

int run_analysis(const AnalysisOptions& options) {
    const std::filesystem::path input_path = "repositories.json";
    const std::filesystem::path output_path = "selected.json";

    auto source = std::make_unique<JsonRepositorySource>();
    auto analyzer = std::make_unique<RepositoryAnalyzer>();
    auto writer = std::make_unique<RepositoryStore>();
    auto report_writer = std::make_unique<ConsoleReportWriter>();

    AnalysisApplication application(
        std::move(source),
        std::move(analyzer),
        std::move(writer),
        std::move(report_writer)
    );

    std::cout << "Dataset: " << input_path.string() << '\n';
    std::cout << "Filter: stars >= " << options.min_stars << '\n';
    std::cout << "Language: " << (options.language.empty() ? "any" : options.language) << '\n';
    std::cout << "Sort: " << options.sort_key << " (descending)\n";
    std::cout << "Top N: " << options.top_n << '\n';

    application.run(options, input_path, output_path, std::cout);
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
