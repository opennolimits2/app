#include "engine/nlvm/symbol_table.hpp"

#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_references.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"

#include <cstddef>
#include <cstring>
#include <unordered_map>
#include <unordered_set>

namespace engine::nlvm {
SymbolTable::SymbolTable() {
    keys.max_load_factor(0.7f);
}

void SymbolTable::reserve(std::size_t count) {
    keys.rehash(static_cast<std::size_t>(static_cast<float>(count) / keys.max_load_factor()));
}

Symbol* SymbolTable::find(char const* text, std::size_t length) {
    if (length == static_cast<std::size_t>(-1)) {
        length = std::strlen(text);
    }
    SymbolKey const key{.text = text, .hash = java_name_hash(text, length)};
    auto const found = keys.find(key);
    if (found == keys.end()) {
        return nullptr;
    }
    return found->symbol.get();
}

void SymbolTable::insert(Symbol* symbol) {
    keys.insert(SymbolKey{.text = symbol->name.c_str(), .hash = symbol->hash, .symbol = IntrusivePointer<Symbol>::retained(symbol)});
}
}
