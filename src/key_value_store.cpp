#include "kv/key_value_store.h"

#include "kv/transaction.h"

#include <map>
#include <mutex>

namespace kv {

bool KeyValueStore::set(const std::string& key, const std::string& value) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (key.empty()) {
        return false;
    }
    values_[key] = value;
    return true;
}

std::optional<std::string> KeyValueStore::get(const std::string& key) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = values_.find(key);
    if (it == values_.end()) {
        return std::nullopt;
    }
    return it->second;
}

bool KeyValueStore::remove(const std::string& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    return values_.erase(key) != 0;
}

bool KeyValueStore::contains(const std::string& key) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return values_.find(key) != values_.end();
}

std::vector<std::string> KeyValueStore::keys() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::string> result;
    result.reserve(values_.size());
    for (const auto& [key, value] : values_) {
        (void)value;
        result.push_back(key);
    }
    return result;
}

std::size_t KeyValueStore::size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return values_.size();
}

void KeyValueStore::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    values_.clear();
}

void KeyValueStore::apply(const Transaction& transaction) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& [key, value] : transaction.changes()) {
        if (value) {
            values_[key] = *value;
        } else {
            values_.erase(key);
        }
    }
}

} // namespace kv
