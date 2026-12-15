#pragma once

#include "kv/command_parser.h"
#include "kv/key_value_store.h"
#include "kv/transaction.h"

#include <cstddef>
#include <iosfwd>
#include <optional>
#include <string>
#include <vector>

namespace kv {

class Application {
public:
    Application();
    explicit Application(KeyValueStore& shared);

    int run(std::istream& input, std::ostream& output);

private:
    bool execute(const Command& command, std::ostream& output);
    static void printHelp(std::ostream& output);
    bool set(const std::string& key, const std::string& value);
    bool remove(const std::string& key);
    std::optional<std::string> get(const std::string& key) const;
    bool contains(const std::string& key) const;
    std::vector<std::string> keys() const;
    std::size_t size() const;

    KeyValueStore owned_;
    KeyValueStore& store_;
    CommandParser parser_;
    std::optional<Transaction> transaction_;
};

} // namespace kv
