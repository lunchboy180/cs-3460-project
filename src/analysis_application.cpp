#include "analysis_application.h"

AnalysisApplication::AnalysisApplication(
    std::unique_ptr<IRepositorySource> source,
    std::unique_ptr<RepositoryAnalyzer> analyzer,
    std::unique_ptr<IRepositoryWriter> writer,
    std::unique_ptr<IReportWriter> report_writer)
    : source_(std::move(source)),
      analyzer_(std::move(analyzer)),
      writer_(std::move(writer)),
      report_writer_(std::move(report_writer)) {}

void AnalysisApplication::run(const AnalysisOptions& options,
                              const std::filesystem::path& input_path,
                              const std::filesystem::path& output_path,
                              std::ostream& report_output) const {
    auto repositories = source_->load(input_path);
    auto selected = analyzer_->select(repositories, options);

    writer_->save(selected, output_path);
    report_writer_->write(selected, report_output);
}
