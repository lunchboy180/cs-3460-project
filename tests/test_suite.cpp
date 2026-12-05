#include "command_line_parser.h"
#include "crawler_application.h"
#include "analysis_application.h"
#include "console_report_writer.h"
#include "github_client.h"
#include "repository_analyzer.h"
#include "repository_parser.h"
#include "repository_source.h"
#include "repository_store.h"
#include "report_writer.h"

#include <nlohmann/json.hpp>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

int failures = 0;
using json = nlohmann::json;

void expect(bool condition, const std::string& test, const std::string& detail) {
    if (!condition) {
        ++failures;
        std::cerr << "FAIL " << test << ": " << detail << '\n';
    }
}

Repository repository(const std::string& owner, const std::string& name,
                      std::uint64_t stars, std::uint64_t forks,
                      const std::string& language, const std::string& updated_at) {
    Repository result;
    result.owner = owner;
    result.name = name;
    result.stars = stars;
    result.forks = forks;
    result.language = language;
    result.updated_at = updated_at;
    return result;
}

bool same_repository(const Repository& left, const Repository& right) {
    return left.owner == right.owner && left.name == right.name &&
        left.description == right.description && left.stars == right.stars &&
        left.forks == right.forks && left.language == right.language &&
        left.size == right.size && left.updated_at == right.updated_at &&
        left.url == right.url;
}

class TemporaryDirectory {
public:
    TemporaryDirectory() {
        const auto timestamp = std::chrono::high_resolution_clock::now()
            .time_since_epoch().count();
        path_ = std::filesystem::temp_directory_path() /
            ("slitherer-tests-" + std::to_string(timestamp));
        std::filesystem::create_directories(path_);
    }

    ~TemporaryDirectory() {
        std::error_code error;
        std::filesystem::remove_all(path_, error);
    }

    const std::filesystem::path& path() const {
        return path_;
    }

private:
    std::filesystem::path path_;
};

json github_item(const std::string& name, std::uint64_t stars) {
    return {
        {"owner", {{"login", "test-owner"}}},
        {"name", name},
        {"description", "A test repository"},
        {"stargazers_count", stars},
        {"forks_count", 3},
        {"language", "C++"},
        {"size", 42},
        {"updated_at", "2026-01-02T03:04:05Z"},
        {"html_url", "https://github.com/test-owner/" + name}
    };
}

std::string github_page(const json& items) {
    return json{{"items", items}}.dump();
}

class FakeGitHubClient : public IGitHubClient {
public:
    explicit FakeGitHubClient(std::vector<std::string> pages)
        : pages_(std::move(pages)) {}

    std::vector<std::string> search_pages(
        const SearchOptions& options) const override {
        ++calls;
        received_options = options;
        return pages_;
    }

    mutable int calls{};
    mutable SearchOptions received_options;

private:
    std::vector<std::string> pages_;
};

class FailingGitHubClient : public IGitHubClient {
public:
    std::vector<std::string> search_pages(
        const SearchOptions&) const override {
        throw GitHubError("simulated GitHub network failure");
    }
};

class FakeRepositoryWriter : public IRepositoryWriter {
public:
    void save(const std::vector<Repository>& repositories,
              const std::filesystem::path& path) const override {
                  saved_repositories = repositories;
                  saved_path = path;
                  ++calls;
              }
              mutable std::vector<Repository> saved_repositories;
              mutable std::filesystem::path saved_path;
              mutable int calls{};
};

class FakeReportWriter : public IReportWriter {
public:
    void write(const std::vector<Repository>& repositories,
               std::ostream& output) const override {
                   written_repositories = repositories;
                   output << "Report for " << repositories.size() << " repositories\n";
                   ++calls;
               }
               mutable std::vector<Repository> written_repositories;
               mutable int calls{};
};

class FakeRepositorySource : public IRepositorySource {
public:
    explicit FakeRepositorySource(std::vector<Repository> repositories)
    : repositories_(std::move(repositories)) {}

    std::vector<Repository> load(const std::filesystem::path&) const override {
        return repositories_;
    }

private:
    std::vector<Repository> repositories_;
};

void test_t1() {
    char executable[] = "Slitherer";
    char slither[] = "--slither";
    char* argv[] = {executable, slither};
    const auto command = CommandLineParser{}.parse(2, argv);
    expect(command.crawl, "T1", "crawl mode was not selected");
    expect(command.search.query == "stars:>=0", "T1",
           "default query was not used");
    expect(command.search.count == 100, "T1",
           "default count was not 100");
}

void test_t2() {
    char executable[] = "Slitherer";
    char slither[] = "--slither";
    char query[] = "language:C++";
    char count[] = "25";
    char* argv[] = {executable, slither, query, count};
    const auto command = CommandLineParser{}.parse(4, argv);
    expect(command.search.query == "language:C++", "T2",
           "custom query was changed");
    expect(command.search.count == 25, "T2",
           "custom count was changed");
}

void test_t3() {
    const char* invalid_counts[] = {"0", "-1", "abc", ""};
    for (const char* invalid_count : invalid_counts) {
        char executable[] = "Slitherer";
        char slither[] = "--slither";
        char query[] = "stars:>=1";
        char* argv[] = {executable, slither, query,
                        const_cast<char*>(invalid_count)};
        bool rejected = false;
        try {
            CommandLineParser{}.parse(4, argv);
        } catch (const std::invalid_argument&) {
            rejected = true;
        }
        expect(rejected, "T3", "invalid count was accepted: " +
               std::string(invalid_count));
    }

    char executable[] = "Slitherer";
    char missing[] = "--top-n";
    char* missing_argv[] = {executable, missing};
    bool missing_rejected = false;
    try {
        CommandLineParser{}.parse(2, missing_argv);
    } catch (const std::invalid_argument&) {
        missing_rejected = true;
    }
    expect(missing_rejected, "T3", "missing option value was accepted");

    char unknown[] = "--unknown";
    char* unknown_argv[] = {executable, unknown};
    bool unknown_rejected = false;
    try {
        CommandLineParser{}.parse(2, unknown_argv);
    } catch (const std::invalid_argument&) {
        unknown_rejected = true;
    }
    expect(unknown_rejected, "T3", "unknown option was accepted");
}

void test_t4() {
    json first_page = json::array();
    json second_page = json::array();
    for (std::size_t i = 0; i < 125; ++i) {
        auto item = github_item("repository-" + std::to_string(i), i);
        (i < 100 ? first_page : second_page).push_back(std::move(item));
    }
    FakeGitHubClient client({
        github_page(first_page),
        github_page(second_page)
    });
    RepositoryParser parser;
    RepositoryStore store;
    FakeReportWriter report_writer;
    CrawlerApplication application(client, parser, store, report_writer);
    TemporaryDirectory temporary_directory;
    SearchOptions options;
    options.query = "stars:>=0";
    options.count = 125;

    const auto repositories = application.run(
        options, temporary_directory.path() / "repositories.json",
        std::cout);

    expect(client.calls == 1, "T4", "crawler did not make one client request");
    expect(client.received_options.query == options.query &&
           client.received_options.count == 125, "T4",
           "crawler changed the requested query or count");
    expect(repositories.size() == 125, "T4",
           "two response pages did not produce 125 repositories");
    if (repositories.size() == 125) {
        expect(repositories.front().name == "repository-0" &&
               repositories.back().name == "repository-124", "T4",
               "response pages were not both parsed in order");
    }
    const auto output_path = temporary_directory.path() / "repositories.json";
    expect(std::filesystem::exists(output_path), "T4",
           "crawler did not save the result set");
    if (std::filesystem::exists(output_path)) {
        const auto saved = JsonRepositorySource{}.load(output_path);
        expect(saved.size() == 125, "T4",
               "crawler did not save the complete result set");
    }
}

void test_t5() {
    FailingGitHubClient client;
    RepositoryParser parser;
    RepositoryStore store;
    FakeReportWriter report_writer;
    CrawlerApplication application(client, parser, store, report_writer);
    TemporaryDirectory temporary_directory;
    const auto output_path = temporary_directory.path() / "repositories.json";
    bool rejected = false;
    try {
        application.run(SearchOptions{}, output_path, std::cout);
    } catch (const GitHubError& error) {
        rejected = std::string(error.what()).find("network failure") !=
            std::string::npos;
    }

    expect(rejected, "T5", "GitHub failure was not reported to the caller");
    expect(!std::filesystem::exists(output_path), "T5",
           "a failed crawl wrote a successful dataset");
}

void test_t6() {
    const std::string body = R"({
        "items": [
            {
                "owner": {"login": "octocat"},
                "name": "Hello-World",
                "description": "A sample project",
                "stargazers_count": 123,
                "forks_count": 45,
                "language": "C++",
                "size": 678,
                "updated_at": "2026-02-03T04:05:06Z",
                "html_url": "https://github.com/octocat/Hello-World"
            },
            {
                "owner": {"login": "octocat"},
                "name": "Null-Fields",
                "description": null,
                "stargazers_count": 7,
                "forks_count": 2,
                "language": null,
                "size": 9,
                "updated_at": "2026-02-04T04:05:06Z",
                "html_url": "https://github.com/octocat/Null-Fields"
            }
        ]
    })";
    const auto repositories = RepositoryParser{}.parse({body});
    expect(repositories.size() == 2, "T6",
           "valid response did not produce two repositories");
    const Repository expected{
        "octocat", "Hello-World", "A sample project", 123, 45, "C++", 678,
        "2026-02-03T04:05:06Z", "https://github.com/octocat/Hello-World"
    };
    if (repositories.size() == 2) {
        expect(same_repository(repositories[0], expected), "T6",
               "repository fields were not mapped correctly");
        expect(repositories[1].description.empty() &&
               repositories[1].language.empty(), "T6",
               "null description/language were not converted to empty strings");
    }
}

void test_t7() {
    const std::vector<std::string> invalid_bodies{
        "{not json",
        "[]",
        R"({"items":[{"owner":{"login":"octocat"}}]})",
        R"({"items":[{"name":"missing-owner","owner":{}}]})"
    };
    for (const auto& body : invalid_bodies) {
        bool rejected = false;
        try {
            RepositoryParser{}.parse({body});
        } catch (const RepositoryParseError& error) {
            rejected = std::string(error.what()).find("page 1") !=
                std::string::npos;
        }
        expect(rejected, "T7",
               "invalid response did not produce a page-specific parse error");
    }

    const std::string valid_page = github_page(
        json::array({github_item("valid", 1)}));
    bool partial_result_rejected = false;
    try {
        RepositoryParser{}.parse({valid_page, "{invalid"});
    } catch (const RepositoryParseError&) {
        partial_result_rejected = true;
    }
    expect(partial_result_rejected, "T7",
           "a malformed later page did not reject the complete parse");
}

void test_t8() {
    TemporaryDirectory temporary_directory;
    const std::vector<Repository> expected{
        {"octocat", "Hello-World", "A sample project", 123, 45, "C++", 678,
         "2026-02-03T04:05:06Z", "https://github.com/octocat/Hello-World"},
        {"example", "Second", "Another project", 10, 2, "Rust", 90,
         "2026-02-04T04:05:06Z", "https://github.com/example/Second"}
    };
    const auto path = temporary_directory.path() / "repositories.json";
    const json fixture = json::array({
        {
            {"owner", "octocat"},
            {"name", "Hello-World"},
            {"description", "A sample project"},
            {"stars", 123},
            {"forks", 45},
            {"language", "C++"},
            {"size", 678},
            {"updated_at", "2026-02-03T04:05:06Z"},
            {"url", "https://github.com/octocat/Hello-World"}
        },
        {
            {"owner", "example"},
            {"name", "Second"},
            {"description", "Another project"},
            {"stars", 10},
            {"forks", 2},
            {"language", "Rust"},
            {"size", 90},
            {"updated_at", "2026-02-04T04:05:06Z"},
            {"url", "https://github.com/example/Second"}
        }
    });
    {
        std::ofstream output(path);
        output << fixture.dump(2);
    }

    const auto loaded = JsonRepositorySource{}.load(path);
    expect(loaded.size() == expected.size(), "T8",
           "valid dataset did not load both records");
    if (loaded.size() == expected.size()) {
        for (std::size_t index = 0; index < loaded.size(); ++index) {
            expect(same_repository(loaded[index], expected[index]), "T8",
                   "loaded repository fields differ at index " +
                   std::to_string(index));
        }
    }
}

void test_t9() {
    TemporaryDirectory temporary_directory;
    const JsonRepositorySource source;
    const auto missing_path = temporary_directory.path() / "missing.json";
    bool missing_rejected = false;
    try {
        source.load(missing_path);
    } catch (const RepositorySourceError& error) {
        missing_rejected = std::string(error.what()).find("Cannot open") !=
            std::string::npos;
    }
    expect(missing_rejected, "T9", "missing dataset was not reported");

    const auto root_path = temporary_directory.path() / "not-array.json";
    {
        std::ofstream output(root_path);
        output << R"({"repositories":[]})";
    }
    bool root_rejected = false;
    try {
        source.load(root_path);
    } catch (const RepositorySourceError& error) {
        root_rejected = std::string(error.what()).find("JSON array") !=
            std::string::npos;
    }
    expect(root_rejected, "T9", "non-array dataset root was not rejected");

    const auto field_path = temporary_directory.path() / "missing-field.json";
    {
        std::ofstream output(field_path);
        output << R"([{"owner":"octocat"}])";
    }
    bool field_rejected = false;
    try {
        source.load(field_path);
    } catch (const RepositorySourceError& error) {
        field_rejected = std::string(error.what()).find("index 0") !=
            std::string::npos;
    }
    expect(field_rejected, "T9",
           "repository missing a required field was not identified");
}

void test_t18() {
    const char* enabled = std::getenv("SLITHERER_LIVE_GITHUB_TEST");
    if (enabled == nullptr || std::string(enabled) != "1") {
        std::cout << "Live GitHub test skipped; set "
                     "SLITHERER_LIVE_GITHUB_TEST=1 to enable it.\n";
        return;
    }

    try {
        SearchOptions options;
        options.query = "repo:octocat/Hello-World";
        options.count = 1;
        const auto pages = GitHubClient{}.search_pages(options);
        const auto repositories = RepositoryParser{}.parse(pages);
        expect(!repositories.empty(), "T18",
               "GitHub returned no matching repositories");
        if (!repositories.empty()) {
            expect(repositories[0].owner == "octocat" &&
                   repositories[0].name == "Hello-World", "T18",
                   "live response did not contain octocat/Hello-World");
        }
    } catch (const std::exception& error) {
        expect(false, "T18", error.what());
    }
}

void test_t10() {
    const std::vector<Repository> input{
        repository("a", "below", 49, 1, "C++", "2026-01-01"),
        repository("b", "equal", 50, 1, "C++", "2026-01-02"),
        repository("c", "above", 51, 1, "C++", "2026-01-03"),
        repository("d", "other", 51, 1, "Rust", "2026-01-04"),
    };

    AnalysisOptions options;
    options.min_stars = 50;
    options.language = "C++";
    options.sort_key = "stars";
    options.top_n = 10;
    const auto cpp = RepositoryAnalyzer{}.select(input, options);
    expect(cpp.size() == 2, "T10", "exact language filter returned wrong count");
    expect(cpp[0].name == "above" && cpp[1].name == "equal", "T10",
           "star filtering or ordering was incorrect");

    options.language.clear();
    const auto all_languages = RepositoryAnalyzer{}.select(input, options);
    expect(all_languages.size() == 3, "T10",
           "empty language filter should accept every language");
}

void test_t11() {
    const std::vector<Repository> input{
        repository("z", "name", 100, 50, "C++", "2026-03-01"),
        repository("b", "alpha", 100, 50, "C++", "2026-03-01"),
        repository("a", "zulu", 100, 50, "C++", "2026-03-01"),
        repository("c", "beta", 90, 100, "C++", "2026-04-01"),
    };

    AnalysisOptions options;
    options.sort_key = "stars";
    options.top_n = 2;
    const auto stars = RepositoryAnalyzer{}.select(input, options);
    expect(stars.size() == 2, "T11", "top-n did not limit to two");
    expect(stars[0].owner == "a" && stars[1].owner == "b", "T11",
           "star ties were not resolved by owner/name ascending");

    options.sort_key = "forks";
    const auto forks = RepositoryAnalyzer{}.select(input, options);
    expect(forks[0].forks == 100 && forks[1].forks == 50, "T11",
           "fork sorting was not descending");
    expect(forks[1].owner == "a", "T11",
           "fork ties were not resolved by owner/name ascending");

    options.sort_key = "updated";
    options.top_n = 10;
    const auto updated = RepositoryAnalyzer{}.select(input, options);
    expect(updated[0].name == "beta", "T11",
           "updated-time sorting was not descending");
}

void test_t12() {
    RepositoryAnalyzer analyzer;
    AnalysisOptions options;
    options.sort_key = "stars";
    options.top_n = 0;

    const auto empty = analyzer.select({}, options);
    expect(empty.empty(), "T12", "empty input returned records");

    const std::vector<Repository> input{
        repository("a", "one", 10, 1, "C++", "2026-01-01"),
        repository("b", "two", 5, 1, "C++", "2026-01-02"),
    };
    const auto zero = analyzer.select(input, options);
    expect(zero.empty(), "T12", "top-n zero returned records");

    options.top_n = 100;
    const auto oversized = analyzer.select(input, options);
    expect(oversized.size() == 2, "T12",
           "oversized limit did not return every eligible record");
}

void test_t13() {
    TemporaryDirectory temporary_directory;
    const auto path = temporary_directory.path() / "saved.json";
    const std::vector<Repository> repositories{
        {"octocat", "Hello-World", "A sample project", 123, 45, "C++", 678,
            "2026-02-03T04:05:06Z", "https://github.com/octocat/Hello-World"},
            {"example", "Second", "", 10, 2, "", 90,
                "2026-02-04T04:05:06Z", "https://github.com/example/Second"}
    };

    RepositoryStore store;
    store.save(repositories, path);

    expect(std::filesystem::exists(path), "T13", "saved file does not exist");

    std::ifstream input(path);
    json parsed;
    input >> parsed;
    expect(parsed.is_array(), "T13", "saved JSON root is not an array");
    expect(parsed.size() == 2, "T13", "saved JSON array size is incorrect");
    expect(parsed[0]["owner"] == "octocat", "T13", "saved owner field mismatch");
    expect(parsed[0]["stars"] == 123, "T13", "saved stars field mismatch");
    expect(parsed[1]["description"] == "", "T13", "saved empty description field mismatch");
}

void test_t14() {
    TemporaryDirectory temporary_directory;
    const auto invalid_path = temporary_directory.path() / "nonexistent_dir" / "file.json";
    RepositoryStore store;
    bool rejected = false;
    try {
        store.save({}, invalid_path);
    } catch (const std::exception&) {
        rejected = true;
    }
    expect(rejected, "T14", "saving to an unwritable path did not raise an error");
}

void test_t15() {
    const std::vector<Repository> repositories{
        {"octocat", "Hello-World", "Sample", 150, 20, "C++", 500, "2026-01-01", "https://github.com/octocat/Hello-World"}
    };
    ConsoleReportWriter writer;
    std::ostringstream output;
    writer.write(repositories, output);

    const auto report = output.str();
    expect(report.find("octocat/Hello-World") != std::string::npos, "T15",
           "report missing repository owner/name");
    expect(report.find("150 stars") != std::string::npos, "T15",
           "report missing stars count");
}

void test_t16() {
    FakeGitHubClient client({github_page(json::array({github_item("integration-repo", 42)}))});
    RepositoryParser parser;
    FakeRepositoryWriter writer;
    FakeReportWriter report_writer;

    CrawlerApplication application(client, parser, writer, report_writer);
    TemporaryDirectory temporary_directory;
    SearchOptions options;
    options.query = "stars:>=0";
    options.count = 1;

    application.run(options, temporary_directory.path() / "repositories.json",
                    std::cout);

    expect(client.calls == 1, "T16", "crawl integration did not call client");
    expect(writer.calls == 1, "T16", "crawl integration did not call writer");
    expect(writer.saved_repositories.size() == 1, "T16", "saved repositories count mismatch");
    expect(writer.saved_repositories[0].name == "integration-repo", "T16", "saved repository data mismatch");
    expect(report_writer.calls == 1, "T16", "crawl integration did not call report writer");
}

void test_t17() {
    const std::vector<Repository> fixture{
        {"a", "low", "", 10, 1, "C++", 0, "2026-01-01", ""},
        {"b", "high", "", 100, 5, "C++", 0, "2026-01-02", ""}
    };
    auto source = std::make_unique<FakeRepositorySource>(fixture);
    auto analyzer = std::make_unique<RepositoryAnalyzer>();
    auto writer = std::make_unique<FakeRepositoryWriter>();
    auto report_writer = std::make_unique<FakeReportWriter>();

    auto* writer_ptr = writer.get();
    auto* report_ptr = report_writer.get();

    AnalysisApplication app(std::move(source), std::move(analyzer),
                            std::move(writer), std::move(report_writer));

    AnalysisOptions options;
    options.min_stars = 50;
    options.sort_key = "stars";
    options.top_n = 10;

    TemporaryDirectory temporary_directory;
    const auto input_path = temporary_directory.path() / "input.json";
    const auto output_path = temporary_directory.path() / "output.json";
    std::ostringstream report_output;

    app.run(options, input_path, output_path, report_output);

    expect(writer_ptr->calls == 1, "T17", "analysis app did not save results");
    expect(writer_ptr->saved_repositories.size() == 1, "T17", "analysis filter count incorrect");
    expect(writer_ptr->saved_repositories[0].name == "high", "T17", "analysis filtered wrong record");
    expect(report_ptr->written_repositories.size() == 1, "T17", "report writer received wrong count");
}

}

int main() {
    test_t1();
    test_t2();
    test_t3();
    test_t4();
    test_t5();
    test_t6();
    test_t7();
    test_t8();
    test_t9();
    test_t10();
    test_t11();
    test_t12();
    test_t13();
    test_t14();
    test_t15();
    test_t16();
    test_t17();
    test_t18();

    if (failures != 0) {
        std::cerr << failures << " assigned test assertion(s) failed.\n";
        return EXIT_FAILURE;
    }
    std::cout << "T1-T18 passed.\n";
    return EXIT_SUCCESS;
}
