#pragma once

#include <cstddef>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace kv {

class Transaction;

class KeyValueStore {
public:
    bool set(const std::string& key, const std::string& value);
    std::optional<std::string> get(const std::string& key) const;
    bool remove(const std::string& key);
    bool contains(const std::string& key) const;
    std::vector<std::string> keys() const;
    std::size_t size() const;
    void clear();
    void apply(const Transaction& transaction);

private:
    std::map<std::string, std::string> values_;
    mutable std::mutex mutex_;
};

} // namespace kv
