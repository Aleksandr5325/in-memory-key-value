#pragma once

#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace kv {

class KeyValueStore {
public:
    bool set(const std::string& key, const std::string& value);
    std::optional<std::string> get(const std::string& key) const;
    bool remove(const std::string& key);
    bool contains(const std::string& key) const;
    std::vector<std::string> keys() const;
    std::size_t size() const;
    void clear();

private:
    std::map<std::string, std::string> values_;
};

} // namespace kv
