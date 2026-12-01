#include "command_line_parser.h"
#include "repository_analyzer.h"

#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

int failures = 0;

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

}

int main() {
    test_t1();
    test_t2();
    test_t3();
    test_t10();
    test_t11();
    test_t12();

    if (failures != 0) {
        std::cerr << failures << " assigned test assertion(s) failed.\n";
        return EXIT_FAILURE;
    }
    std::cout << "T1, T2, T3, T10, T11, and T12 passed.\n";
    return EXIT_SUCCESS;
}
