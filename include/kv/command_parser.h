#pragma once

#include <string>
#include <vector>

namespace kv {

struct Command {
    std::string name;
    std::vector<std::string> arguments;
};

class CommandParser {
public:
    Command parse(const std::string& line) const;

private:
    static std::vector<std::string> tokenize(const std::string& line);
};

} // namespace kv
