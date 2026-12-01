#include "command_line_parser.h"

#include <limits>
#include <algorithm>
#include <stdexcept>
#include <string>

namespace {
std::uint64_t parse_unsigned(const std::string& text, const std::string& name) {
    if (text.empty() || text.front() == '-') {
        throw std::invalid_argument(name + " must be a non-negative integer");
    }
    if (!std::all_of(text.begin(), text.end(), [](unsigned char character) {
            return character >= '0' && character <= '9';
        })) {
        throw std::invalid_argument(name + " must be a non-negative integer");
    }
    std::size_t parsed = 0;
    try {
        const auto value = std::stoull(text, &parsed);
        if (parsed != text.size()) {
            throw std::invalid_argument(name + " must be a non-negative integer");
        }
        return value;
    } catch (const std::out_of_range&) {
        throw std::invalid_argument(name + " is too large");
    }
}

std::string require_value(int& index, int argc, char* argv[], const std::string& option) {
    if (index + 1 >= argc) {
        throw std::invalid_argument(option + " requires a value");
    }
    return argv[++index];
}
}

CommandLineOptions CommandLineParser::parse(int argc, char* argv[]) const {
    CommandLineOptions command;
    command.crawl = argc > 1 && std::string(argv[1]) == "--slither";
    if (command.crawl) {
        if (argc > 4) throw std::invalid_argument("usage: Slitherer --slither [query] [count]");
        if (argc > 2) command.search.query = argv[2];
        if (argc > 3) {
            const auto count = parse_unsigned(argv[3], "count");
            if (count == 0 || count > std::numeric_limits<std::size_t>::max()) {
                throw std::invalid_argument("count must be a positive integer");
            }
            command.search.count = static_cast<std::size_t>(count);
        }
        return command;
    }

    for (int index = 1; index < argc; ++index) {
        const std::string argument = argv[index];
        if (argument == "--help") {
            command.help = true;
            return command;
        } else if (argument == "--min-stars") {
            command.analysis.min_stars = parse_unsigned(require_value(index, argc, argv, argument), "min-stars");
        } else if (argument == "--language") {
            command.analysis.language = require_value(index, argc, argv, argument);
        } else if (argument == "--sort") {
            const auto sort_key = require_value(index, argc, argv, argument);
            if (sort_key != "stars" && sort_key != "forks" && sort_key != "updated") {
                throw std::invalid_argument("sort must be one of: stars, forks, updated");
            }
            command.analysis.sort_key = sort_key;
        } else if (argument == "--top-n") {
            const auto top_n = parse_unsigned(require_value(index, argc, argv, argument), "top-n");
            if (top_n > std::numeric_limits<std::size_t>::max()) {
                throw std::invalid_argument("top-n is too large");
            }
            command.analysis.top_n = static_cast<std::size_t>(top_n);
        } else {
            throw std::invalid_argument("unknown option: " + argument + "\nuse --help for help");
        }
    }
    return command;
}

std::string CommandLineParser::help_text() const {
    return "Usage: Slitherer [--min-stars n] [--language name] "
           "[--sort stars|forks|updated] [--top-n n]\n"
           "       Slitherer --slither [query] [count]\n";
}
