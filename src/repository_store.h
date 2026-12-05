#pragma once

#include "repository_writer.h"

class RepositoryStore : public IRepositoryWriter {
public:
    void save(const std::vector<Repository>& repositories,
              const std::filesystem::path& path) const override;
    void print(const std::vector<Repository>& repositories) const;
};
