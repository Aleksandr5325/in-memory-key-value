#pragma once

#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace kv {

class KeyValueStore;

class Transaction {
public:
    bool set(const std::string& key, const std::string& value);
    bool remove(const std::string& key, const KeyValueStore& store);
    std::optional<std::string> get(const std::string& key, const KeyValueStore& store) const;
    bool contains(const std::string& key, const KeyValueStore& store) const;
    std::vector<std::string> keys(const KeyValueStore& store) const;
    std::size_t size(const KeyValueStore& store) const;
    // std::nullopt means the key is deleted
    const std::map<std::string, std::optional<std::string>>& changes() const;
    bool empty() const;

private:
    std::map<std::string, std::optional<std::string>> changes_;
};

} // namespace kv
