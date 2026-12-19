#pragma once

#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"

#include <cstdint>
#include <unordered_set>

namespace engine::nlvm {
struct Compiler;
struct VariableDeclaration;
struct FieldVariableDeclaration;
struct ExpressionView;
struct Assembler;
struct Declaration;

struct VariableDeclaration : Declaration {
    VariableDeclaration(SourceLocation const& location, std::int32_t modifiers_value, Symbol* name_value, ExpressionView* initializer_value,
                        VariableFlag variable_flags_value);
    ~VariableDeclaration() override;

    ExpressionView* initializer = nullptr;
    VariableFlag variable_flags = {};

    VariableDeclaration const* query_variable_declaration() const override;
    virtual FieldVariableDeclaration const* query_field_variable_declaration() const;
    virtual bool generate_push_value_code(Compiler* compiler, Assembler* assembler, std::int32_t this_slot, SourceLocation const* location) = 0;
    virtual bool generate_pre_store_code(Compiler* compiler, Assembler* assembler, std::int32_t this_slot, bool keep_value,
                                         SourceLocation const* location) = 0;
    virtual bool generate_store_code(Compiler* compiler, Assembler* assembler, bool keep_value, SourceLocation const* location) = 0;
};
}
