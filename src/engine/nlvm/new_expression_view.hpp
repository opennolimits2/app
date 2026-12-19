#pragma once

#include "engine/nlvm/class_declaration.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_list_view.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/method_declaration.hpp"
#include "engine/nlvm/nlvm_assembler.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"

namespace engine::nlvm {
struct ExpressionListView;

struct NewExpressionView : ExpressionView {
    NewExpressionView(SourceLocation const& location, ExpressionView* type_value, ExpressionListView const* arguments_value);

    ExpressionView* type = nullptr;
    ExpressionListView const* arguments = nullptr;
    ClassDeclaration* class_declaration = nullptr;
    MethodDeclaration* constructor = nullptr;

    bool check_rvalue(Compiler* compiler) override;
    bool requires_this() const override;
    bool generate_push_value_code(Compiler* compiler, Assembler* assembler) const override;
};
}
