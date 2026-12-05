#pragma once

#include <vector>
#include <ostream>
#include "github_types.h"

class IReportWriter {
public:
    virtual ~IReportWriter() = default;
    virtual void write(const std::vector<Repository>& repositories,
                       std::ostream& output) const = 0;
};
