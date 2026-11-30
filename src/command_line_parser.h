#pragma once

#include "github_types.h"

#include <string>

struct CommandLineOptions {
    bool crawl{};
    bool help{};
    SearchOptions search;
    AnalysisOptions analysis;
};

class CommandLineParser {
public:
    CommandLineOptions parse(int argc, char* argv[]) const;
    std::string help_text() const;
};
