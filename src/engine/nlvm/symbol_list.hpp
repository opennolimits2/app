#pragma once

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"

#include <unordered_set>
#include <vector>

namespace engine::nlvm {
struct SymbolList : ASTObjectWithLocation {
    explicit SymbolList(SourceLocation const& location);
    ~SymbolList() override;

    std::vector<IntrusivePointer<Symbol>> symbols;

    void prepend(Symbol* symbol);
};
}
