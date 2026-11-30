#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

struct Repository {
    std::string owner;
    std::string name;
    std::string description;
    std::uint64_t stars{};
    std::uint64_t forks{};
    std::string language;
    std::uint64_t size{};
    std::string updated_at;
    std::string url;
};

// Inputs for selecting repositories. An empty language matches every language;
// supported sort keys are "stars", "forks", and "updated".
struct AnalysisOptions {
    std::uint64_t min_stars{};
    std::string language; // empty means any language
    std::string sort_key{"stars"};
    std::size_t top_n{10};
};

struct SearchOptions {
    std::string query{"stars:>=0"};
    std::size_t count{100};
};
