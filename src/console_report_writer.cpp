#include "console_report_writer.h"
#include <iostream>

void ConsoleReportWriter::write(const std::vector<Repository>& repositories, std::ostream& output) const {
    output << "OWNER/NAME STARS FORKS LANGUAGE UPDATED\n";
    for (const auto& repository : repositories) {
        output << repository.owner << '/' << repository.name << " | " << repository.stars << " stars | "
               << repository.forks << " forks | " << repository.language << " | "
               << repository.size << " KB | " << repository.url << '\n';
    }
    output << "Repositories: " << repositories.size() << '\n';
}
