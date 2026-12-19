#include "engine/nlvm/local_variable_decl_stmt.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/nesting_scope.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_statement_calls.hpp"
#include "engine/nlvm/variable_decl_item.hpp"

#include <cstdint>

namespace engine::nlvm {
LocalVariableDeclStmt::LocalVariableDeclStmt(Compiler* compiler, SourceLocation const& location, std::int32_t modifiers_value,
                                             ASTObject* type_expression, std::int32_t extra_dimensions, VariableDeclItemList const* items)
    : Statement(location), modifiers(modifiers_value) {
    contains_declaration = true;
    for (auto const* const entry : items->items) {
        auto const* const item = static_cast<VariableDeclItem const*>(entry);
        auto* const declaration = compiler->create_object<LocalVariableDeclaration>(
            item->location, modifiers_value, type_expression,
            static_cast<std::int32_t>(static_cast<std::uint32_t>(item->dimension_count) + static_cast<std::uint32_t>(extra_dimensions)),
            item->name.get(), item->initializer);
        declarations.push_back(declaration);
    }
}

bool LocalVariableDeclStmt::resolve(Compiler* compiler) {
    if (resolve_passed != 0) {
        return true;
    }
    NestingScope scope(compiler);
    if (!scope.within_limit(&location)) {
        return false;
    }
    resolve_passed = 1;
    for (auto* const declaration : declarations) {
        if (!declaration->check(compiler)) {
            resolve_passed = 0;
            continue;
        }
        if (!declaration->resolve(compiler)) {
            resolve_passed = 0;
        }
    }
    return resolve_passed != 0;
}

bool LocalVariableDeclStmt::generate_code(Compiler* compiler, Assembler* assembler, std::int32_t*, std::int32_t*) {
    if (resolve_passed == 0) {
        return false;
    }
    auto generated = true;
    for (auto* const declaration : declarations) {
        auto const declaration_generated = declaration->generate_code(compiler, assembler);
        generated = declaration_generated && generated;
    }
    return generated;
}
}
