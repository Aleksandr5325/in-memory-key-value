#include "kv/command_parser.h"

#include <cctype>
#include <sstream>

namespace kv {

Command CommandParser::parse(const std::string& line) const {
    const auto tokens = tokenize(line);
    if (tokens.empty()) {
        return {};
    }

    Command command{tokens.front(), {}};
    command.arguments.assign(tokens.begin() + 1, tokens.end());
    for (char& symbol : command.name) {
        symbol = static_cast<char>(std::toupper(static_cast<unsigned char>(symbol)));
    }
    return command;
}

std::vector<std::string> CommandParser::tokenize(const std::string& line) {
    std::istringstream input(line);
    std::vector<std::string> tokens;
    std::string token;
    while (input >> token) {
        tokens.push_back(token);
    }
    return tokens;
}

} // namespace kv
