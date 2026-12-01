#include "repository_source.h"

#include <nlohmann/json.hpp>

#include <fstream>
#include <string>

using json = nlohmann::json;

namespace {
Repository parse_repository(const json& item) {
    Repository repository;
    repository.owner = item.at("owner").get<std::string>();
    repository.name = item.at("name").get<std::string>();
    repository.description = item.at("description").get<std::string>();
    repository.stars = item.at("stars").get<std::uint64_t>();
    repository.forks = item.at("forks").get<std::uint64_t>();
    repository.language = item.at("language").get<std::string>();
    repository.size = item.at("size").get<std::uint64_t>();
    repository.updated_at = item.at("updated_at").get<std::string>();
    repository.url = item.at("url").get<std::string>();
    return repository;
}
}

std::vector<Repository>
JsonRepositorySource::load(const std::filesystem::path& path) const {
    std::ifstream input(path);
    if (!input) {
        throw RepositorySourceError(
            "Cannot open repository dataset: " + path.string());
    }

    try {
        const json root = json::parse(input);
        if (!root.is_array()) {
            throw RepositorySourceError(
                "Repository dataset must be a JSON array");
        }

        std::vector<Repository> repositories;
        repositories.reserve(root.size());
        for (std::size_t index = 0; index < root.size(); ++index) {
            try {
                repositories.push_back(parse_repository(root[index]));
            } catch (const json::exception& error) {
                throw RepositorySourceError(
                    "Invalid repository at index " + std::to_string(index) +
                    ": " + error.what());
            }
        }
        return repositories;
    } catch (const json::exception& error) {
        throw RepositorySourceError(
            "Cannot read repository dataset " + path.string() + ": " +
            error.what());
    }
}
