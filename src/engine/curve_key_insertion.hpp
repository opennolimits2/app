#pragma once

#include <algorithm>
#include <vector>

namespace engine {

template <typename Key>
void set_curve_key(std::vector<Key>& keys, float position, Key const& key) {
    auto const found = std::lower_bound(keys.begin(), keys.end(), position, [](Key const& existing, float value) { return existing.position < value; });
    if (found == keys.end()) {
        keys.push_back(key);
        return;
    }
    if (found->position == position) {
        found->value = key.value;
        return;
    }
    keys.insert(found, key);
}

}
