#include "github_client.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <string>
#include <vector>
#include <httplib.h>

namespace {
constexpr std::size_t github_page_size = 100;

std::string encode_query_component(const std::string& value) {
    constexpr char hex_digits[] = "0123456789ABCDEF";
    std::string encoded;

    for (unsigned char character : value) {
        if (std::isalnum(character) || character == '-' || character == '_' ||
            character == '.' || character == '~') {
            encoded += static_cast<char>(character);
        } else {
            encoded += '%';
            encoded += hex_digits[character >> 4];
            encoded += hex_digits[character & 0x0F];
        }
    }

    return encoded;
}
}

std::vector<std::string>
GitHubClient::search_pages(const SearchOptions& options) const {
    if (options.count == 0) {
        throw GitHubError("GitHub search count must be positive");
    }

    httplib::Client client("https://api.github.com");

    httplib::Headers headers{
        {"Accept", "application/vnd.github+json"},
        {"X-GitHub-Api-Version", "2026-03-10"},
        {"User-Agent", "cs3460-github-crawler"}
    };
    if (const char* token = std::getenv("GITHUB_TOKEN")) {
        headers.emplace("Authorization", std::string("Bearer ") + token);
    }

    std::vector<std::string> bodies;
    std::size_t requested_count = 0;
    std::size_t page = 1;
    while (requested_count < options.count) {
        const std::size_t page_size = std::min(
            github_page_size, options.count - requested_count);
        const std::string path =
            "/search/repositories?q=" +
            encode_query_component(options.query) +
            "&per_page=" + std::to_string(page_size) +
            "&page=" + std::to_string(page);

        auto result = client.Get(path, headers);
        if (!result) {
            throw GitHubError("GitHub request failed due to a transport error");
        }
        if (result->status != 200) {
            throw GitHubError(
                "GitHub request failed with HTTP status " +
                std::to_string(result->status));
        }

        bodies.push_back(result->body);
        requested_count += page_size;
        ++page;
    }

    return bodies;
}