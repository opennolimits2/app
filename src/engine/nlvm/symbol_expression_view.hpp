#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/nlvm/class_declaration.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_list_view.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "engine/nlvm/symbol.hpp"

#include <cstdint>

namespace engine::nlvm {
struct ExpressionListView;

struct SymbolExpressionView : ExpressionView {
    SymbolExpressionView(SourceLocation const& location, Symbol* name_value);
    ~SymbolExpressionView() override;

    IntrusivePointer<Symbol> name;
    DeclarationView const* declaration = nullptr;
    DeclarationView const* member_declaration = nullptr;
    ClassDeclaration const* declaring_class = nullptr;
    ConstructorCall keyword = ConstructorCall::none;

    ExpressionView const* as_symbol_expression() const override;
    bool check_type(Compiler* compiler) override;
    bool check_rvalue(Compiler* compiler) override;
    bool check_lvalue(Compiler* compiler) override;
    bool check_method(Compiler* compiler, ExpressionListView const* arguments) override;
    void compute_constant_value(Compiler* compiler, ConstantValue* constant) const override;
    bool refers_to(Compiler const* compiler, Declaration const* variable) const override;
    bool is_this() const override;
    bool is_super() const override;
    bool requires_this() const override;
    bool generate_push_value_code(Compiler* compiler, Assembler* assembler) const override;
    bool generate_pre_store_code(Compiler* compiler, Assembler* assembler, bool keep_value) const override;
    bool generate_store_code(Compiler* compiler, Assembler* assembler, bool keep_value) const override;
    bool generate_pre_method_call_code(Compiler* compiler, Assembler* assembler) const override;
    bool generate_method_call_code(Compiler* compiler, Assembler* assembler) const override;
};
}
