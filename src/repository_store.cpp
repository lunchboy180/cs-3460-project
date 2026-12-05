#include "repository_store.h"

#include <nlohmann/json.hpp>
#include <fstream>
#include <stdexcept>

void RepositoryStore::save(const std::vector<Repository>& repositories, const std::filesystem::path& path) const {
    nlohmann::json output = nlohmann::json::array();
    for (const auto& repository : repositories) {
        output.push_back({
            {"owner", repository.owner},
            {"name", repository.name},
            {"description", repository.description},
            {"stars", repository.stars},
            {"forks", repository.forks},
            {"language", repository.language},
            {"size", repository.size},
            {"updated_at", repository.updated_at},
            {"url", repository.url}
        });
    }

    std::ofstream output_file(path);
    if (!output_file) {
        throw std::runtime_error("Could not open output file: " + path.string());
    }
    output_file << output.dump(2) << '\n';
    if (!output_file) {
        throw std::runtime_error("Could not write output file: " + path.string());
    }
}
