#include "engine/nlvm/symbol_list.hpp"

#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"

#include <vector>

namespace engine::nlvm {
void SymbolList::prepend(Symbol* symbol) {
    symbols.insert(symbols.begin(), IntrusivePointer<Symbol>::retained(symbol));
}

SymbolList::SymbolList(SourceLocation const& location) : ASTObjectWithLocation(location) {
}

SymbolList::~SymbolList() = default;
}
