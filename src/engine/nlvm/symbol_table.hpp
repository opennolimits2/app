#pragma once

#include "engine/file_path.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"

#include <cstddef>
#include <unordered_set>

namespace engine::nlvm {
struct SymbolTable {
    SymbolKeySet keys;

    SymbolTable();
    SymbolTable(SymbolTable const&) = delete;
    SymbolTable& operator=(SymbolTable const&) = delete;
    void reserve(std::size_t count);
    Symbol* find(char const* text, std::size_t length);
    void insert(Symbol* symbol);
};
}
