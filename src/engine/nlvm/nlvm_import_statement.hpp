#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine::nlvm {
struct ImportStmt : ASTObjectWithLocation {
    ImportStmt(SourceLocation const& location, Symbol* import_name, std::uint8_t wildcard_import);
    ~ImportStmt() override;

    IntrusivePointer<Symbol> name;
    ImportStmt* next_import = nullptr;
    std::vector<std::string> components;
    std::uint8_t wildcard = 0;

    bool qualify_class_name(Symbol const* name, std::string* qualified);
    bool check_import(Compiler* compiler);

private:
    static void split_text(std::string const& text, char delimiter, std::vector<std::string>* parts);
};
}
