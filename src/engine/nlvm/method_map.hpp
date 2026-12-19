#pragma once

#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"

namespace engine::nlvm {
struct MethodDeclaration;

struct MethodMap {
    SymbolKeyMap<MethodDeclaration> map;

    MethodMap();
    MethodMap(MethodMap const&) = delete;
    MethodMap& operator=(MethodMap const&) = delete;
    MethodDeclaration** find(Symbol* name) const;
    void insert(Symbol* name, MethodDeclaration* method);
};
}
