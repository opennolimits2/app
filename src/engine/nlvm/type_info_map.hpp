#pragma once

#include "engine/file_path.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"

#include <cstddef>
#include <unordered_set>

namespace engine::nlvm {
struct TypeInfoMap {
    SymbolKeyValueMap<TypeInfo> map;

    TypeInfoMap();
    TypeInfoMap(TypeInfoMap const&) = delete;
    TypeInfoMap& operator=(TypeInfoMap const&) = delete;
    void reserve(std::size_t count);
    TypeInfo* find(Symbol* name) const;
    void insert(Symbol* name, TypeInfo const* type);
};
}
