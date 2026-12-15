#include "kv/application.h"

#include <iostream>
#include <string>

namespace kv {

Application::Application() : store_(owned_) {
}

Application::Application(KeyValueStore& shared) : store_(shared) {
}

int Application::run(std::istream& input, std::ostream& output) {
    output << "In-memory key-value store. Type HELP for commands.\n";
    std::string line;
    while (std::getline(input, line)) {
        if (!execute(parser_.parse(line), output)) {
            break;
        }
    }
    transaction_.reset();
    return 0;
}

bool Application::execute(const Command& command, std::ostream& output) {
    if (command.name.empty()) {
        return true;
    }
    if (command.name == "SET") {
        if (command.arguments.size() != 2) {
            output << "ERR usage: SET <key> <value>\n";
        } else if (set(command.arguments[0], command.arguments[1])) {
            output << "OK\n";
        } else {
            output << "ERR key must not be empty\n";
        }
    } else if (command.name == "GET") {
        if (command.arguments.size() != 1) {
            output << "ERR usage: GET <key>\n";
        } else {
            const auto value = get(command.arguments[0]);
            output << (value ? *value : "(nil)") << '\n';
        }
    } else if (command.name == "DEL") {
        if (command.arguments.size() != 1) {
            output << "ERR usage: DEL <key>\n";
        } else {
            output << (remove(command.arguments[0]) ? "1" : "0") << '\n';
        }
    } else if (command.name == "EXISTS") {
        if (command.arguments.size() != 1) {
            output << "ERR usage: EXISTS <key>\n";
        } else {
            output << (contains(command.arguments[0]) ? "1" : "0") << '\n';
        }
    } else if (command.name == "KEYS") {
        if (!command.arguments.empty()) {
            output << "ERR usage: KEYS\n";
        } else {
            const auto allKeys = keys();
            for (const auto& key : allKeys) {
                output << key << '\n';
            }
            output << "(" << allKeys.size() << " keys)\n";
        }
    } else if (command.name == "SIZE") {
        if (!command.arguments.empty()) {
            output << "ERR usage: SIZE\n";
        } else {
            output << size() << '\n';
        }
    } else if (command.name == "CLEAR") {
        if (!command.arguments.empty()) {
            output << "ERR usage: CLEAR\n";
        } else if (transaction_) {
            output << "ERR CLEAR is not allowed inside a transaction\n";
        } else {
            store_.clear();
            output << "OK\n";
        }
    } else if (command.name == "BEGIN") {
        if (!command.arguments.empty()) {
            output << "ERR usage: BEGIN\n";
        } else if (transaction_) {
            output << "ERR transaction already started\n";
        } else {
            transaction_.emplace();
            output << "OK\n";
        }
    } else if (command.name == "COMMIT") {
        if (!command.arguments.empty()) {
            output << "ERR usage: COMMIT\n";
        } else if (!transaction_) {
            output << "ERR no transaction\n";
        } else {
            store_.apply(*transaction_);
            transaction_.reset();
            output << "OK\n";
        }
    } else if (command.name == "ROLLBACK") {
        if (!command.arguments.empty()) {
            output << "ERR usage: ROLLBACK\n";
        } else if (!transaction_) {
            output << "ERR no transaction\n";
        } else {
            transaction_.reset();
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
           << "BEGIN              start a transaction\n"
           << "COMMIT             apply a transaction\n"
           << "ROLLBACK           discard a transaction\n"
           << "QUIT               exit\n";
}

bool Application::set(const std::string& key, const std::string& value) {
    if (transaction_) {
        return transaction_->set(key, value);
    }
    return store_.set(key, value);
}

bool Application::remove(const std::string& key) {
    if (transaction_) {
        return transaction_->remove(key, store_);
    }
    return store_.remove(key);
}

std::optional<std::string> Application::get(const std::string& key) const {
    if (transaction_) {
        return transaction_->get(key, store_);
    }
    return store_.get(key);
}

bool Application::contains(const std::string& key) const {
    if (transaction_) {
        return transaction_->contains(key, store_);
    }
    return store_.contains(key);
}

std::vector<std::string> Application::keys() const {
    if (transaction_) {
        return transaction_->keys(store_);
    }
    return store_.keys();
}

std::size_t Application::size() const {
    if (transaction_) {
        return transaction_->size(store_);
    }
    return store_.size();
}

} // namespace kv
