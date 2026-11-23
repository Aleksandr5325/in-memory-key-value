#pragma once

#include "kv/command_parser.h"
#include "kv/key_value_store.h"

#include <iosfwd>

namespace kv {

class Application {
public:
    int run(std::istream& input, std::ostream& output);

private:
    bool execute(const Command& command, std::ostream& output);
    static void printHelp(std::ostream& output);

    KeyValueStore store_;
    CommandParser parser_;
};

} // namespace kv
