#include "engine/nlvm/class_declaration_map.hpp"

#include "engine/nlvm/class_declaration.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <unordered_map>
#include <unordered_set>

namespace engine::nlvm {
ClassDeclarationMap::ClassDeclarationMap() {
    map.max_load_factor(0.7f);
}

void ClassDeclarationMap::reserve(std::size_t count) {
    map.rehash(static_cast<std::size_t>(static_cast<float>(count) / map.max_load_factor()));
}

std::size_t ClassDeclarationMap::size() const {
    return map.size();
}

ClassDeclaration* ClassDeclarationMap::at(std::size_t index) const {
    return std::next(map.begin(), static_cast<std::ptrdiff_t>(index))->second;
}

ClassDeclaration* ClassDeclarationMap::find_unchecked() const {
    for (auto const& entry : map) {
        if (entry.second->check_passed == 0) {
            return entry.second;
        }
    }
    return nullptr;
}

ClassDeclaration* ClassDeclarationMap::find_unchecked_hierarchy() const {
    for (auto const& entry : map) {
        if (!entry.second->hierarchy_checked && entry.second->check_passed != 0) {
            return entry.second;
        }
    }
    return nullptr;
}

void ClassDeclarationMap::erase_declaration(ClassDeclaration* declaration) {
    while (true) {
        auto const found = std::find_if(map.begin(), map.end(), [declaration](auto const& entry) { return entry.second == declaration; });
        if (found == map.end()) {
            return;
        }
        map.erase(found);
    }
}
}
