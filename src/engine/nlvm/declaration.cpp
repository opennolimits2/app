#include "engine/nlvm/nlvm_syntax.hpp"

#include "engine/nlvm/class_declaration.hpp"
#include "engine/nlvm/code_block_declaration.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/symbol.hpp"
#include "engine/nlvm/variable_declaration.hpp"

#include <cstdint>
#include <string>
#include <typeinfo>

namespace engine::nlvm {
namespace {
char const* declaration_type_name(Declaration const* declaration) {
    if (declaration == nullptr) {
        throw std::bad_typeid();
    }
    return typeid(*declaration).name();
}
}

bool Declaration::report_declaration_not_implemented(Compiler* compiler, char const* suffix) const {
    std::string text("Not implemented yet: ");
    text.append(declaration_type_name(this));
    text.append(suffix);
    compiler->add_internal_error(text.c_str(), location);
    return false;
}

Declaration::Declaration(SourceLocation const& location, std::int32_t modifiers_value, Symbol* name_value)
    : ASTObjectWithLocation(location), modifiers(modifiers_value), name(IntrusivePointer<Symbol>::retained(name_value)) {}

Declaration::~Declaration() = default;

bool Declaration::check(Compiler* compiler) {
    return report_declaration_not_implemented(compiler, "::checkDeclaration");
}

bool Declaration::resolve(Compiler* compiler) {
    return report_declaration_not_implemented(compiler, "::checkDefinition");
}

ClassDeclaration const* Declaration::query_class_declaration() const {
    return nullptr;
}

VariableDeclaration const* Declaration::query_variable_declaration() const {
    return nullptr;
}

CodeBlockDeclaration const* Declaration::query_code_block_declaration() const {
    return nullptr;
}
}
