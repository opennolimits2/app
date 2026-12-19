#pragma once

#include "engine/nlvm/ast_object.hpp"
#include "engine/nlvm/local_variable_declaration.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/statement.hpp"
#include "engine/nlvm/variable_decl_item_list.hpp"

#include <cstdint>
#include <vector>

namespace engine::nlvm {
struct LocalVariableDeclStmt : Statement {
    LocalVariableDeclStmt(Compiler* compiler, SourceLocation const& location, std::int32_t modifiers_value, ASTObject* type_expression,
                          std::int32_t extra_dimensions, VariableDeclItemList const* items);

    std::int32_t modifiers = 0;
    std::vector<LocalVariableDeclaration*> declarations;

    bool resolve(Compiler* compiler) override;
    bool generate_code(Compiler* compiler, Assembler* assembler, std::int32_t* first_label, std::int32_t* second_label) override;
};
}
