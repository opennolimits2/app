#pragma once

#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"

#include <cstdint>
#include <unordered_set>

namespace engine::nlvm {
struct Declaration;

struct DeclarationScope {
    SymbolKeyMap<Declaration> map;
    std::int32_t first_local_index = 0;

    explicit DeclarationScope(std::int32_t first_local_index_value);
    DeclarationScope(DeclarationScope const&) = delete;
    DeclarationScope& operator=(DeclarationScope const&) = delete;
    Declaration** find(Symbol* name) const;
    void insert(Symbol* name, Declaration* const* declaration);
};
}
