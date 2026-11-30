#pragma once

#include "github_types.h"

#include <vector>

class RepositoryAnalyzer {
public:
    std::vector<Repository> select(const std::vector<Repository>& input,
                                   const AnalysisOptions& options) const;
};
