#pragma once

#include "engine/nlvm/ast_object.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"
#include "engine/nlvm/variable_declaration.hpp"

#include <cstdint>
#include <unordered_set>

namespace engine::nlvm {
struct Compiler;
struct VariableDeclaration;
struct Assembler;
struct Declaration;

struct LocalVariableDeclaration : VariableDeclaration {
    LocalVariableDeclaration(SourceLocation const& location, std::int32_t modifiers, ASTObject* type_expression_value, std::int32_t dimensions,
                             Symbol* variable_name, ASTObject* initial_value);
    ~LocalVariableDeclaration() override;

    ASTObject* type_expression = nullptr;
    std::int32_t dimension_count = 0;
    std::int32_t local_slot = 0;

    bool assigns_definitely(Compiler const* compiler, Declaration const* declaration) const override;
    bool check(Compiler* compiler) override;
    bool resolve(Compiler* compiler) override;
    bool generate_code(Compiler* compiler, Assembler* assembler);
    bool generate_push_value_code(Compiler* compiler, Assembler* assembler, std::int32_t unused_slot, SourceLocation const* location) override;
    bool generate_pre_store_code(Compiler* compiler, Assembler* assembler, std::int32_t unused_slot, bool keep_value,
                                 SourceLocation const* location) override;
    bool generate_store_code(Compiler* compiler, Assembler* assembler, bool keep_value, SourceLocation const* location) override;
};
}
