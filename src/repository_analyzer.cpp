#include "repository_analyzer.h"
#include "github_types.h"

#include <algorithm>
#include <stdexcept>

namespace {
bool matches_filters(const Repository& r, const AnalysisOptions& options) {
    if (r.stars < options.min_stars) {
        return false;
    }
    if (!options.language.empty() &&
        r.language != options.language) {
        return false;
    }
    return true;
}
}

std::vector<Repository>
RepositoryAnalyzer::select(const std::vector<Repository>& input,
                           const AnalysisOptions& options) const {
    std::vector<Repository> result;
    for (const Repository& r : input) {
        if (matches_filters(r, options)) {
            result.push_back(r);
        }
    }
    auto compare_by_stars = [](const Repository& a, const Repository& b) {
        if (a.stars != b.stars) return a.stars > b.stars;
        if (a.owner != b.owner) return a.owner < b.owner;
        return a.name < b.name;
    };
    auto compare_by_forks = [](const Repository& a, const Repository& b) {
        if (a.forks != b.forks) return a.forks > b.forks;
        if (a.owner != b.owner) return a.owner < b.owner;
        return a.name < b.name;
    };
    auto compare_by_updated = [](const Repository& a, const Repository& b) {
        if (a.updated_at != b.updated_at) return a.updated_at > b.updated_at;
        if (a.owner != b.owner) return a.owner < b.owner;
        return a.name < b.name;
    };
    if (options.sort_key == "stars") {
        std::sort(result.begin(), result.end(), compare_by_stars);
    } else if (options.sort_key == "forks") {
        std::sort(result.begin(), result.end(), compare_by_forks);
    } else if (options.sort_key == "updated") {
        std::sort(result.begin(), result.end(), compare_by_updated);
    } else {
        throw std::invalid_argument("unsupported sort key: " + options.sort_key);
    }
    if (result.size() > options.top_n) {
        result.resize(options.top_n);
    }
    return result;
}
