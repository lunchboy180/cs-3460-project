#include "repository_parser.h"

#include <nlohmann/json.hpp>

using json = nlohmann::json;

namespace {
Repository parse_repository(const json& item) {
    Repository repository;
    repository.owner = item.at("owner").at("login").get<std::string>();
    repository.name = item.at("name").get<std::string>();
    repository.description = item.at("description").is_null()
        ? "" : item.at("description").get<std::string>();
    repository.stars = item.at("stargazers_count").get<std::uint64_t>();
    repository.forks = item.at("forks_count").get<std::uint64_t>();
    repository.language = item.at("language").is_null()
        ? "" : item.at("language").get<std::string>();
    repository.size = item.at("size").get<std::uint64_t>();
    repository.updated_at = item.at("updated_at").get<std::string>();
    repository.url = item.at("html_url").get<std::string>();
    return repository;
}
}

std::vector<Repository>
RepositoryParser::parse(const std::vector<std::string>& bodies) const {
    std::vector<Repository> repos;

    for (std::size_t page = 0; page < bodies.size(); ++page) {
        try {
            const auto root = json::parse(bodies[page]);
            if (!root.is_object() || !root.at("items").is_array()) {
                throw RepositoryParseError(
                    "Cannot parse GitHub response page " +
                    std::to_string(page + 1) +
                    ": response must contain an items array");
            }
            for (const auto& item : root.at("items")) {
                repos.push_back(parse_repository(item));
            }
        } catch (const json::exception& error) {
            throw RepositoryParseError(
                "Cannot parse GitHub response page " +
                std::to_string(page + 1) + ": " + error.what());
        }
    }

    return repos;
}