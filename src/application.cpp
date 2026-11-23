#include "kv/application.h"

#include <iostream>
#include <string>

namespace kv {

int Application::run(std::istream& input, std::ostream& output) {
    output << "In-memory key-value store. Type HELP for commands.\n";
    std::string line;
    while (std::getline(input, line)) {
        if (!execute(parser_.parse(line), output)) {
            break;
        }
    }
    return 0;
}

bool Application::execute(const Command& command, std::ostream& output) {
    if (command.name.empty()) {
        return true;
    }
    if (command.name == "SET") {
        if (command.arguments.size() != 2) {
            output << "ERR usage: SET <key> <value>\n";
        } else if (store_.set(command.arguments[0], command.arguments[1])) {
            output << "OK\n";
        } else {
            output << "ERR key must not be empty\n";
        }
    } else if (command.name == "GET") {
        if (command.arguments.size() != 1) {
            output << "ERR usage: GET <key>\n";
        } else {
            const auto value = store_.get(command.arguments[0]);
            output << (value ? *value : "(nil)") << '\n';
        }
    } else if (command.name == "DEL") {
        if (command.arguments.size() != 1) {
            output << "ERR usage: DEL <key>\n";
        } else {
            output << (store_.remove(command.arguments[0]) ? "1" : "0") << '\n';
        }
    } else if (command.name == "EXISTS") {
        if (command.arguments.size() != 1) {
            output << "ERR usage: EXISTS <key>\n";
        } else {
            output << (store_.contains(command.arguments[0]) ? "1" : "0") << '\n';
        }
    } else if (command.name == "KEYS") {
        if (!command.arguments.empty()) {
            output << "ERR usage: KEYS\n";
        } else {
            const auto allKeys = store_.keys();
            for (const auto& key : allKeys) {
                output << key << '\n';
            }
            output << "(" << allKeys.size() << " keys)\n";
        }
    } else if (command.name == "SIZE") {
        if (!command.arguments.empty()) {
            output << "ERR usage: SIZE\n";
        } else {
            output << store_.size() << '\n';
        }
    } else if (command.name == "CLEAR") {
        if (!command.arguments.empty()) {
            output << "ERR usage: CLEAR\n";
        } else {
            store_.clear();
            output << "OK\n";
        }
    } else if (command.name == "HELP") {
        printHelp(output);
    } else if (command.name == "QUIT" || command.name == "EXIT") {
        output << "Bye.\n";
        return false;
    } else {
        output << "ERR unknown command\n";
    }
    return true;
}

void Application::printHelp(std::ostream& output) {
    output << "SET <key> <value>  save a value\n"
           << "GET <key>          read a value\n"
           << "DEL <key>          delete a value\n"
           << "EXISTS <key>       check a key\n"
           << "KEYS               list keys\n"
           << "SIZE               show number of keys\n"
           << "CLEAR              remove all values\n"
           << "QUIT               exit\n";
}

} // namespace kv
