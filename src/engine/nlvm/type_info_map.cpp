#include "engine/nlvm/type_info_map.hpp"

#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"

#include <cstddef>
#include <unordered_map>
#include <unordered_set>

namespace engine::nlvm {
TypeInfo* TypeInfoMap::find(Symbol* name) const {
    auto const held_name = IntrusivePointer<Symbol>::retained(name);
    SymbolKey const key{.text = name->name.c_str(), .hash = name->hash};
    auto const found = map.find(key);
    TypeInfo* result = nullptr;
    if (found != map.end()) {
        result = const_cast<TypeInfo*>(&found->second);
    }
    return result;
}

void TypeInfoMap::insert(Symbol* name, TypeInfo const* type) {
    map.insert({SymbolKey{.text = name->name.c_str(), .hash = name->hash, .symbol = IntrusivePointer<Symbol>::retained(name)}, *type});
}

TypeInfoMap::TypeInfoMap() {
    map.max_load_factor(0.7f);
}

void TypeInfoMap::reserve(std::size_t count) {
    map.rehash(static_cast<std::size_t>(static_cast<float>(count) / map.max_load_factor()));
}
}
