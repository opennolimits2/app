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
#include <string>

namespace engine::nlvm {
struct ExpressionListView;

struct DotExpressionView : ExpressionView {
    DotExpressionView(SourceLocation const& location, ExpressionView* object_value, Symbol* member_name_value);
    ~DotExpressionView() override;

    ExpressionView* object = nullptr;
    ExpressionView* member = nullptr;
    IntrusivePointer<Symbol> member_name;
    TypeInfo declared_type;
    TypeInfo object_type;
    ClassDeclaration* class_declaration = nullptr;
    ClassDeclaration const* member_owner = nullptr;
    ClassDeclaration const* method_owner = nullptr;
    bool static_access = false;
    bool type_access = false;
    bool array_access = false;
    bool special_call = false;
    bool object_converted = false;
    bool constant_field = false;
    ConstantNumber constant_number{};

    bool check_object_type(Compiler* compiler);
    bool check_type(Compiler* compiler) override;
    bool check_rvalue(Compiler* compiler) override;
    bool check_lvalue(Compiler* compiler) override;
    bool check_method(Compiler* compiler, ExpressionListView const* arguments) override;
    void compute_constant_value(Compiler* compiler, ConstantValue* constant) const override;
    bool requires_this() const override;
    bool generate_push_value_code(Compiler* compiler, Assembler* assembler) const override;
    bool generate_pre_store_code(Compiler* compiler, Assembler* assembler, bool keep_value) const override;
    bool generate_store_code(Compiler* compiler, Assembler* assembler, bool keep_value) const override;
    bool generate_pre_method_call_code(Compiler* compiler, Assembler* assembler) const override;
    bool generate_method_call_code(Compiler* compiler, Assembler* assembler) const override;
    bool is_array_length() const;
    bool object_supports_member_access() const;

private:
    static std::string quoted_type_name(TypeInfo const& type);
};
}
