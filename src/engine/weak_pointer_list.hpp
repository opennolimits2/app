#pragma once

#include <memory>
#include <utility>
#include <vector>

namespace engine {

template <typename Object>
void remove_expired_weak_pointers(std::vector<std::weak_ptr<Object>>& pointers) {
    for (auto index = pointers.size(); index != 0; --index) {
        if (!pointers[index - 1].expired()) {
            continue;
        }
        if (index != pointers.size()) {
            pointers[index - 1] = std::move(pointers.back());
        }
        pointers.pop_back();
    }
}

}
