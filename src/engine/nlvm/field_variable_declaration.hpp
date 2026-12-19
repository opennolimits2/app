#pragma once

#include "engine/nlvm/ast_object.hpp"
#include "engine/nlvm/class_declaration.hpp"
#include "engine/nlvm/method_extras.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"
#include "engine/nlvm/variable_declaration.hpp"

#include <cstdint>
#include <unordered_set>

namespace engine::nlvm {
struct Compiler;
struct ClassDeclaration;
struct VariableDeclaration;
struct FieldVariableDeclaration;
struct ExpressionView;
struct Assembler;
struct ConstantValue;
struct Declaration;

struct FieldVariableDeclaration : VariableDeclaration {
    FieldVariableDeclaration(SourceLocation const& location, std::int32_t modifiers, ExpressionView* type_expression_value, std::int32_t dimensions,
                             Symbol* name_value, ASTObject* initial_value, MethodExtras const* method_extras);
    ~FieldVariableDeclaration() override;

    ExpressionView* type_expression = nullptr;
    ClassDeclaration* declared_in_class = nullptr;
    std::int32_t dimension_count = 0;
    std::int32_t field_index = 0;
    MethodExtras extras;

    FieldVariableDeclaration const* query_field_variable_declaration() const override;
    bool assigns_definitely(Compiler const* compiler, Declaration const* declaration) const override;
    bool check(Compiler* compiler) override;
    bool resolve(Compiler* compiler) override;
    bool generate_push_value_code(Compiler* compiler, Assembler* assembler, std::int32_t this_slot, SourceLocation const* location) override;
    bool generate_pre_store_code(Compiler* compiler, Assembler* assembler, std::int32_t this_slot, bool keep_value,
                                 SourceLocation const* location) override;
    bool generate_store_code(Compiler* compiler, Assembler* assembler, bool keep_value, SourceLocation const* location) override;
    bool generate_code(Compiler* compiler, Assembler* assembler);

private:
    static bool is_default_constant(TypeInfo const& type, ConstantValue const& constant);
};
}
