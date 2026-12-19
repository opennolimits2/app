#pragma once

#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"

namespace engine::nlvm {
struct Declaration;

struct LocalDeclarationMap {
    SymbolKeyMap<Declaration> map;

    LocalDeclarationMap();
    LocalDeclarationMap(LocalDeclarationMap const&) = delete;
    LocalDeclarationMap& operator=(LocalDeclarationMap const&) = delete;
    Declaration** find(Symbol* name) const;
    void insert(Symbol* name, Declaration* const* declaration);
};
}
