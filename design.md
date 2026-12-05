# Slitherer System Design and Evaluation

## Overview

Slitherer is a C++ GitHub repository crawler and analyzer. It queries the
GitHub Search API, converts responses into repository records, saves the
records as JSON, and analyzes a saved dataset by filtering, sorting, and
selecting the top results. This document describes the implemented system and
its evaluated behavior. Network access, parsing, analysis, file I/O, and
presentation are separated so most behavior can be tested without GitHub or a
particular filesystem.

## 1. Requirements Analysis

The following requirements describe observable behavior and provide IDs for the
test plan.

| ID | Requirement |
|---|---|
| R1 | The program shall accept a GitHub repository search query and a positive total result count, using documented defaults when arguments are omitted. |
| R2 | The program shall request up to the requested total count from GitHub, using pagination when necessary and an optional authentication token, and shall report a usable error when a request fails. |
| R3 | The program shall parse GitHub Search JSON into repository records containing owner, name, description, stars, forks, language, size, update time, and URL. JSON `null` descriptions and languages shall be represented as empty strings. |
| R4 | The program shall load a previously exported JSON array of repository records and reject an unreadable or malformed dataset. |
| R5 | Analysis shall retain repositories with stars greater than or equal to `min-stars`, and optionally retain only an exact language match. An empty language filter shall mean any language. |
| R6 | Analysis shall sort results by stars, forks, or update time in descending order, using owner and name as deterministic tie-breakers, and shall return no more than `top-n` records. |
| R7 | The program shall print a human-readable report and export the selected repositories as a valid, indented JSON array containing the same records. |
| R8 | Invalid command-line values, missing option values, unknown options, zero search counts, and negative numeric values shall produce an error and a nonzero exit status rather than silently using a fallback. |

The crawler workflow is:

1. Read command-line search options.
2. Request enough GitHub response pages to collect at most the requested total.
3. Parse the responses into `Repository` values.
4. Print and save `repositories.json`.

The analysis workflow is:

1. Read analysis options.
2. Load `repositories.json`.
3. Filter and sort the records.
4. Limit the result to `top-n`, save `selected.json`, and print the report.

## 2. System Design

### 2.1 Design rationale

The implementation separates API access, response parsing, dataset loading,
analysis, persistence, and report formatting into distinct classes and
interfaces. The application classes coordinate these responsibilities and
receive collaborators through references or `std::unique_ptr`. This follows
single responsibility and dependency inversion:

- API transport does not parse JSON.
- Parsing does not decide which repositories are selected.
- Analysis does not write files or print to the console.
- The application coordinates use cases but does not contain business rules.
- External failures are distinct from an empty successful result; they are
  reported as exceptions (or an equivalent explicit error type).

### 2.2 Major classes

#### `Repository`

`Repository` is the domain value object. It stores `owner`, `name`,
`description`, `stars`, `forks`, `language`, `size`, `updated_at`, and `url`.
It has no network or file dependencies. Its value semantics make it easy to
compare expected records in unit tests.

#### `SearchOptions` and `AnalysisOptions`

These structures hold validated use-case input. `SearchOptions` contains
`query` and `count`. `AnalysisOptions` contains `min_stars`, `language`,
`sort_key`, and `top_n`. Command-line parsing validates values before creating
these objects.

#### `IGitHubClient` / `GitHubClient`

`IGitHubClient` defines the API boundary. `GitHubClient` is the production
implementation using HTTPS and `GITHUB_TOKEN` when present. It URL-encodes the
query, requests pages of at most GitHub's page size, stops at the requested
total, and throws a `GitHubError` for transport or non-success HTTP responses.
A `FakeGitHubClient` can be used in tests, so tests do not depend on network
availability, rate limits, or credentials.

#### `IRepositoryParser` / `RepositoryParser`

`RepositoryParser` converts GitHub Search JSON response bodies into
`std::vector<Repository>`. It owns schema mapping, including nested
`owner.login` and nullable GitHub fields. It throws a parsing error for invalid
JSON or missing required fields instead of returning partial, success-shaped
data.

#### `IRepositorySource` / `JsonRepositorySource`

`JsonRepositorySource` loads the exported repository dataset from a path. It
validates that the root is an array and maps every required property. Keeping
loading separate from saving allows analysis tests to use an in-memory source
or a temporary fixture.

#### `RepositoryAnalyzer`

`RepositoryAnalyzer` owns the domain rules for filtering, sorting, and
limiting. Its public operation accepts a repository collection and
`AnalysisOptions`, returning a new collection without mutating the input. It
uses local comparator functions for stars, forks, and updated time, with owner
and name as deterministic tie-breakers.

Representative interface:

```cpp
class RepositoryAnalyzer {
public:
    std::vector<Repository> select(
        const std::vector<Repository>& input,
        const AnalysisOptions& options) const;
};
```

#### `IRepositoryWriter` / `RepositoryStore`

`RepositoryStore` serializes repository records to JSON and writes them to a
path. It reports open and write failures as exceptions. Reporting is deliberately
not part of this class; it belongs to `IReportWriter`, which prevents file
formatting and console formatting from becoming one responsibility.

#### `IReportWriter` / `ConsoleReportWriter`

`ConsoleReportWriter` formats the selected records and summary information for
the user. The interface permits a string-stream writer in tests, which makes
headers, counts, and selected rows directly assertable.

#### `CommandLineParser`

`CommandLineParser` converts `argc`/`argv` into either a crawl command or an
analysis command. It owns defaults, required-value checks, numeric validation,
and help text. It rejects unknown options and invalid values before invoking a
workflow. In particular, it validates a positive crawl count, allows
`top-n=0` as a valid empty selection, and rejects numeric overflow.

#### `CrawlerApplication`

`CrawlerApplication` coordinates the crawl use case: it obtains response
bodies from `IGitHubClient`, passes them to `IRepositoryParser`, then invokes
the writer and report writer.

#### `AnalysisApplication`

`AnalysisApplication` coordinates the analysis use case: it loads records from
`IRepositorySource`, asks `RepositoryAnalyzer` for the selected records, then
exports and reports them. It does not contain filtering or sorting rules.

### 2.3 Representative interfaces

```cpp
class IGitHubClient {
public:
    virtual ~IGitHubClient() = default;
    // Returns response bodies for pages; throws GitHubError on request failure.
    virtual std::vector<std::string> search_pages(
        const SearchOptions& options) const = 0;
};

class IRepositoryParser {
public:
    virtual ~IRepositoryParser() = default;
    virtual std::vector<Repository> parse(
        const std::vector<std::string>& bodies) const = 0;
};

class IRepositorySource {
public:
    virtual ~IRepositorySource() = default;
    virtual std::vector<Repository> load(
        const std::filesystem::path& path) const = 0;
};

class IRepositoryWriter {
public:
    virtual ~IRepositoryWriter() = default;
    virtual void save(const std::vector<Repository>& repositories,
                      const std::filesystem::path& path) const = 0;
};

class IReportWriter {
public:
    virtual ~IReportWriter() = default;
    virtual void write(const std::vector<Repository>& repositories,
                       std::ostream& output) const = 0;
};
```

The implemented concrete classes are `GitHubClient`, `RepositoryParser`,
`JsonRepositorySource`, `RepositoryStore`, and `ConsoleReportWriter`.
`RepositoryAnalyzer::select` implements filtering, sorting, and limiting.
`exporter.cpp` retains JSON conversion helpers; file persistence is performed
by `RepositoryStore`.

### 2.4 Class relationships

```mermaid
classDiagram
    class Repository
    class SearchOptions
    class AnalysisOptions
    class CommandLineParser

    class IGitHubClient {
        <<interface>>
        +search_pages(SearchOptions) vector~string~
    }
    class GitHubClient
    IGitHubClient <|.. GitHubClient

    class IRepositoryParser {
        <<interface>>
        +parse(vector~string~) vector~Repository~
    }
    class RepositoryParser
    IRepositoryParser <|.. RepositoryParser

    class IRepositorySource {
        <<interface>>
        +load(path) vector~Repository~
    }
    class JsonRepositorySource
    IRepositorySource <|.. JsonRepositorySource

    class RepositoryAnalyzer {
        +select(vector~Repository~, AnalysisOptions) vector~Repository~
    }

    class IRepositoryWriter {
        <<interface>>
        +save(vector~Repository~, path)
    }
    class RepositoryStore
    IRepositoryWriter <|.. RepositoryStore

    class IReportWriter {
        <<interface>>
        +write(vector~Repository~, ostream)
    }
    class ConsoleReportWriter
    IReportWriter <|.. ConsoleReportWriter

    class CrawlerApplication
    class AnalysisApplication
    CommandLineParser ..> SearchOptions : creates
    CommandLineParser ..> AnalysisOptions : creates
    CrawlerApplication --> IGitHubClient : uses
    CrawlerApplication --> IRepositoryParser : uses
    CrawlerApplication --> IRepositoryWriter : uses
    CrawlerApplication --> IReportWriter : uses
    AnalysisApplication --> IRepositorySource : uses
    AnalysisApplication --> RepositoryAnalyzer : uses
    AnalysisApplication --> IRepositoryWriter : uses
    AnalysisApplication --> IReportWriter : uses
    RepositoryParser ..> Repository : creates
    JsonRepositorySource ..> Repository : creates
    RepositoryAnalyzer ..> Repository : selects
```

`CrawlerApplication` receives its collaborators as non-owning const
references; `AnalysisApplication` owns its source, analyzer, and writers with
`std::unique_ptr`. The arrows labeled “uses” are dependency injection points;
production code supplies real implementations, while tests provide fakes.
`Repository` is a value type used by the parser, source, analyzer, and writers
rather than a base class hierarchy.

### 2.5 Class interactions

For a crawl, `CommandLineParser` validates a `SearchOptions` value.
`CrawlerApplication` calls `IGitHubClient::search_pages`, passes all returned
bodies to `IRepositoryParser::parse`, and sends the resulting records to
`IRepositoryWriter`. It then invokes `IReportWriter`. A failed HTTP response
or malformed body is propagated as an explicit error and reported at the
process boundary by `main`.

For analysis, `CommandLineParser` creates `AnalysisOptions`.
`AnalysisApplication` asks `IRepositorySource` for records and calls
`RepositoryAnalyzer::select`. The analyzer first applies the minimum-star and
language predicates, then selects the requested comparator, sorts descending,
and truncates to `top_n`. The selected records are passed unchanged to both
the JSON writer and report writer, ensuring the two outputs describe the same
result.

The implemented classes address R1-R4 through the command, client, parser, and
source collaborators; R5-R6 through `RepositoryAnalyzer`; R7 through the writer
interfaces; and R8 through `CommandLineParser` and exception handling in
`main`. No class needs to know both transport details and analysis rules.

### 2.6 C++ language features used

- **Classes, access control, and object relationships:** application and
  service classes expose public operations and keep collaborator state private.
  `CrawlerApplication` composes its workflow from injected references;
  `AnalysisApplication` owns its collaborators.
- **Constructors and destructors:** application constructors initialize their
  collaborators, and the polymorphic interfaces have virtual default
  destructors so derived implementations can be safely destroyed through
  interface pointers.
- **Inheritance and runtime polymorphism:** `GitHubClient`,
  `RepositoryParser`, `JsonRepositorySource`, `RepositoryStore`, and
  `ConsoleReportWriter` implement interfaces using `override`; tests substitute
  fake implementations at those boundaries.
- **Smart pointers:** `AnalysisApplication` uses `std::unique_ptr` to own its
  collaborators and transfer ownership into the application.
- **Exceptions:** parsing, file access, API failures, and invalid command-line
  values raise descriptive exceptions; `main` reports failures and returns a
  nonzero status.
- **STL containers and algorithms:** repository and response data use
  `std::vector`; `RepositoryAnalyzer` uses `std::sort` and comparator
  functions.

`Repository` and the option types are intentionally simple public-field value
structures, while behavior and collaborator state are encapsulated in classes.

## 3. Tests

The test suite is a standalone C++ test executable registered with CTest (it
does not use GoogleTest). It uses fake collaborators, temporary JSON files, and
`std::ostringstream` report output. `tests/test_suite.cpp` contains the
repeatable offline tests and an opt-in live GitHub test.

### 3.1 Implemented test cases

| Test | Target | Input / setup | Expected result |
|---|---|---|---|
| T1 | R1, `CommandLineParser` | Parse no crawl query/count arguments. | Default query is `stars:>=0` and count is 100. |
| T2 | R1, R8, `CommandLineParser` | Parse a custom query and count of 25. | A `SearchOptions` with the exact query and count is produced. |
| T3 | R8, `CommandLineParser` | Try count `0`, `-1`, a nonnumeric value, a missing value, and an unknown option. | Each input is rejected with `std::invalid_argument`. |
| T4 | R2, `CrawlerApplication` and parsing boundary | Give a fake client two response bodies representing 125 repositories and request 125. | The application passes the requested query/count to the fake, parses both bodies, and saves all 125. This does not independently test production HTTP paging. |
| T5 | R2, error propagation | Configure a fake client to throw a simulated network error. | The error propagates and no successful dataset is written. |
| T6 | R3, `RepositoryParser` | Parse a valid GitHub response containing nested `owner.login`, one normal language, and null description/language. | One `Repository` has all mapped values; null fields become empty strings. |
| T7 | R3, parser errors | Pass malformed JSON, a non-object response, or an item missing `name`/`owner.login`. | Parsing throws a clear error and does not return partial success. |
| T8 | R4, `JsonRepositorySource` | Load a valid exported JSON array with two records. | Both records are reconstructed with the same field values. |
| T9 | R4, source errors | Use a missing file, a non-array root, and an array missing required fields. | Each case raises an error identifying the load/format problem. Malformed JSON is not separately exercised here. |
| T10 | R5, analyzer filtering | Analyze records with stars below, equal to, and above `min_stars`; repeat with an exact language and with an empty language. | Equal/above records remain; below records are removed; empty language accepts all languages. |
| T11 | R6, analyzer sorting | Provide records with ties for stars and forks and different owners/names; also check update-time ordering. | Stars and forks sort descending with owner tie-breaking, update time sorts descending, and `top_n=2` caps the star/fork results. The test does not exercise an update-time tie. |
| T12 | R6, edge limits | Analyze an empty input, `top_n=0`, and `top_n` larger than the input. | Empty input remains empty; zero returns no records; an oversized limit returns every eligible record without error. |
| T13 | R7, `RepositoryStore` | Save two repositories to a temporary path and parse the resulting file as JSON. | The file is a valid two-item array with selected field values preserved. Indentation and every field are not individually asserted. |
| T14 | R7, writer errors | Save to an unavailable or unwritable path. | A write/open error is raised rather than silently succeeding. |
| T15 | R7, `ConsoleReportWriter` | Write a known repository to an `ostringstream`. | The report contains the owner/name and star count. The test does not assert the header or summary count. |
| T16 | R1-R8, crawl integration | Inject fake client, parser, writer, and report writer into `CrawlerApplication`. | The client, writer, and report writer are called, and the parsed repository is saved. Call order is implemented sequentially but is not separately asserted. |
| T17 | R4-R8, analysis integration | Inject a source containing two records and writer/report fakes. | The minimum-star filter leaves the expected repository for export and reporting. |
| T18 | R2, R3, live GitHub integration | With `SLITHERER_LIVE_GITHUB_TEST=1`, request and parse `octocat/Hello-World` through the production client and parser. | GitHub returns at least one repository and the first parsed record is `octocat/Hello-World`. The test is skipped unless explicitly enabled. |

### 3.2 Test coverage

| Requirement | Supporting tests | Coverage |
|---|---|---|
| R1 — query and count inputs | T1, T2, T4, T16 | Defaults, custom values, and crawler forwarding to a fake client |
| R2 — GitHub retrieval and failure handling | T4, T5, T18 | Fake response parsing and simulated error; production HTTP is covered only by opt-in T18 |
| R3 — JSON parsing | T6, T7, T18 | Field mapping, nullable fields, invalid responses, and optional live parsing |
| R4 — dataset loading | T8, T9, T17 | Valid records and missing-file/invalid-shape errors |
| R5 — filtering | T10, T17 | Minimum stars and exact/empty language behavior |
| R6 — sorting and top limit | T11, T12 | Descending sort keys, tested tie-breaks, empty/zero/oversized limits |
| R7 — output | T4, T13-T17 | Saved dataset, file-write error, report fields, and application integration |
| R8 — validation and error reporting | T3, T5, T7, T9, T14 | Parser/source/writer errors; executable exit status is not asserted by the unit tests |

The component tests isolate parsing, analysis, and output so a failure
identifies the responsible class. The two integration tests exercise the
injected collaborators across both application workflows. The live test is
skipped unless explicitly enabled, so the default suite does not rely on
network access.

## 4. Evaluation Results

### 4.1 Execution

The project was built from the current source with `cmake --build --preset
default`, which completed successfully (`ninja: no work to do`). The registered
test suite was then run with the live-test flag enabled:

```text
$env:SLITHERER_LIVE_GITHUB_TEST = "1"
ctest --test-dir build --output-on-failure
```

Result: **1/1 CTest test passed** (0 failures) with
`SLITHERER_LIVE_GITHUB_TEST=1`. Running `build/SlithererTests.exe` with the same
environment variable reported `T1-T18 passed` and exited successfully. This
includes a successful live search and parse of `octocat/Hello-World`.

| Test(s) | Expected result | Actual result | Status |
|---|---|---|---|
| T1-T3 | Defaults/custom options are parsed; invalid crawl counts and invalid option forms are rejected. | Offline assertions passed. | Pass |
| T4-T5 | Fake multi-body crawl is saved; simulated API error propagates without a successful save. | Offline assertions passed. | Pass |
| T6-T9 | GitHub JSON mapping and null handling work; invalid response and dataset inputs are rejected. | Offline assertions passed. | Pass |
| T10-T12 | Filters, supported ordering, tie-break checks, and result limits behave as expected. | Offline assertions passed. | Pass |
| T13-T15 | JSON save and write error behavior work; report contains the asserted repository fields. | Offline assertions passed. | Pass |
| T16-T17 | Crawl and analysis applications send results to their injected writers/reporters. | Offline assertions passed. | Pass |
| T18 | Live GitHub search finds `octocat/Hello-World`. | Production client returned and parser identified `octocat/Hello-World`. | Pass |

### 4.2 Build and test instructions

Install CMake, Ninja, a C++20 compiler, and vcpkg with the required packages.
Set `VCPKG_ROOT` to the vcpkg installation directory, then run `build.sh` on
Linux or `build.bat` on Windows. The scripts configure and build using the
`default` CMake preset. Run the tests from the repository root with
`ctest --test-dir build --output-on-failure`. On Windows, the test executable
can also be run directly as `build\SlithererTests.exe`.

To attempt T18, set `SLITHERER_LIVE_GITHUB_TEST=1` before running the test
executable or CTest. This test requires network access and can be affected by
GitHub availability or rate limits.

### 4.3 Limitations

No tests failed, including the live GitHub search and parse. The live test
verifies a successful single-result production API request, but the
fake-client pagination case still does not verify the production client’s
actual multi-page HTTP requests. Some output formatting details, updated-time
tie-breaking, and the executable’s nonzero exit status for invalid input are
implemented but are not directly asserted by the current tests.
