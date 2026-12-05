#pragma once

#include <memory>
#include <filesystem>
#include "repository_source.h"
#include "repository_analyzer.h"
#include "repository_writer.h"
#include "report_writer.h"

class AnalysisApplication {
public:
    AnalysisApplication(
        std::unique_ptr<IRepositorySource> source,
        std::unique_ptr<RepositoryAnalyzer> analyzer,
        std::unique_ptr<IRepositoryWriter> writer,
        std::unique_ptr<IReportWriter> report_writer);

    void run(const AnalysisOptions& options,
             const std::filesystem::path& input_path,
             const std::filesystem::path& output_path,
             std::ostream& report_output) const;

private:
    std::unique_ptr<IRepositorySource> source_;
    std::unique_ptr<RepositoryAnalyzer> analyzer_;
    std::unique_ptr<IRepositoryWriter> writer_;
    std::unique_ptr<IReportWriter> report_writer_;
};
