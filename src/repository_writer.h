#pragma once

#include <vector>
#include <filesystem>
#include "github_types.h"

class IRepositoryWriter {
public:
    virtual ~IRepositoryWriter() = default;
    virtual void save(const std::vector<Repository>& repositories,
                      const std::filesystem::path& path) const = 0;
};
