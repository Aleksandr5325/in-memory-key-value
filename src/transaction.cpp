#include "kv/transaction.h"

#include "kv/key_value_store.h"

#include <set>

namespace kv {

bool Transaction::set(const std::string& key, const std::string& value) {
    if (key.empty()) {
        return false;
    }
    changes_[key] = value;
    return true;
}

bool Transaction::remove(const std::string& key, const KeyValueStore& store) {
    const bool existed = contains(key, store);
    changes_[key] = std::nullopt;
    return existed;
}

std::optional<std::string> Transaction::get(const std::string& key, const KeyValueStore& store) const {
    const auto it = changes_.find(key);
    if (it != changes_.end()) {
        return it->second;
    }
    return store.get(key);
}

bool Transaction::contains(const std::string& key, const KeyValueStore& store) const {
    const auto it = changes_.find(key);
    if (it != changes_.end()) {
        return it->second.has_value();
    }
    return store.contains(key);
}

std::vector<std::string> Transaction::keys(const KeyValueStore& store) const {
    const auto stored = store.keys();
    std::set<std::string> visible(stored.begin(), stored.end());
    for (const auto& [key, value] : changes_) {
        if (value) {
            visible.insert(key);
        } else {
            visible.erase(key);
        }
    }
    return std::vector<std::string>(visible.begin(), visible.end());
}

std::size_t Transaction::size(const KeyValueStore& store) const {
    return keys(store).size();
}

const std::map<std::string, std::optional<std::string>>& Transaction::changes() const {
    return changes_;
}

bool Transaction::empty() const {
    return changes_.empty();
}

} // namespace kv
