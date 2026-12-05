#pragma once

#include "report_writer.h"

class ConsoleReportWriter : public IReportWriter {
public:
    void write(const std::vector<Repository>& repositories,
               std::ostream& output) const override;
};
