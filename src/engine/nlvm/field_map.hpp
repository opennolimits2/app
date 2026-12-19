#pragma once

#include "engine/file_path.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"

#include <cstddef>
#include <unordered_set>

namespace engine::nlvm {
struct VariableDeclaration;

struct FieldMap {
    SymbolKeyMap<VariableDeclaration> map;

    FieldMap();
    FieldMap(FieldMap const&) = delete;
    FieldMap& operator=(FieldMap const&) = delete;
    VariableDeclaration** find(Symbol* name) const;
    void insert(Symbol* name, VariableDeclaration* declaration);
    std::size_t size() const;
};
}
