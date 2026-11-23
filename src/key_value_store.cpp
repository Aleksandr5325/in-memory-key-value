#include "kv/key_value_store.h"

#include <map>

namespace kv {

bool KeyValueStore::set(const std::string& key, const std::string& value) {
    if (key.empty()) {
        return false;
    }
    values_[key] = value;
    return true;
}

std::optional<std::string> KeyValueStore::get(const std::string& key) const {
    const auto it = values_.find(key);
    if (it == values_.end()) {
        return std::nullopt;
    }
    return it->second;
}

bool KeyValueStore::remove(const std::string& key) {
    return values_.erase(key) != 0;
}

bool KeyValueStore::contains(const std::string& key) const {
    return values_.find(key) != values_.end();
}

std::vector<std::string> KeyValueStore::keys() const {
    std::vector<std::string> result;
    result.reserve(values_.size());
    for (const auto& [key, value] : values_) {
        (void)value;
        result.push_back(key);
    }
    return result;
}

std::size_t KeyValueStore::size() const {
    return values_.size();
}

void KeyValueStore::clear() {
    values_.clear();
}

} // namespace kv
