#include "engine/nlvm/cast_expression_view.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nesting_scope.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <array>
#include <string>

namespace engine::nlvm {
CastExpressionView::CastExpressionView(SourceLocation const& location, ExpressionView* type_value, ExpressionView* operand_value)
    : ExpressionView(location), type(type_value), operand(operand_value) {
}

bool CastExpressionView::refers_to(Compiler const* compiler, DeclarationView const* variable) const {
    if (!is_variable) {
        return false;
    }
    return operand->refers_to(compiler, variable);
}

bool CastExpressionView::requires_this() const {
    if (type->requires_this()) {
        return true;
    }
    return operand->requires_this();
}

bool CastExpressionView::generate_push_value_code(Compiler* compiler, Assembler* assembler) const {
    if (!is_value) {
        return false;
    }
    if (generate_push_constant_code(compiler, assembler)) {
        return true;
    }
    return operand->generate_push_value_code(compiler, assembler);
}

bool CastExpressionView::check_rvalue(Compiler* compiler) {
    if (is_value) {
        return true;
    }
    NestingScope scope(compiler);
    if (!scope.within_limit(&location)) {
        return false;
    }
    auto const operand_checked = operand->check_rvalue(compiler);
    if (!type->check_type(compiler)) {
        return is_value;
    }
    is_value = true;
    auto const& cast_type = type->value_type;
    if (cast_type.type == TypeInfoType::class_name) {
        std::string descriptor = "L";
        descriptor.append(cast_type.descriptor->name);
        descriptor.push_back(';');
        value_type.set_descriptor(compiler->intern_string(descriptor));
    } else if (cast_type.type == TypeInfoType::descriptor && cast_type.descriptor->name == "L;") {
        compiler->add_error(CompilerMessageCode::syntax_error_with_text, "(null)", location);
        is_value = false;
    } else {
        value_type.assign(type->value_type);
    }
    if (!operand_checked || !is_value) {
        return is_value;
    }
    is_value = false;
    if (compiler->convert_for_cast(&location, &operand, &value_type)) {
        checked = operand->checked;
        is_value = true;
    }
    return is_value;
}

void CastExpressionView::compute_constant_value(Compiler* compiler, ConstantValue* constant) const {
    operand->compute_constant_value(compiler, constant);
    if (value_type.equals(operand->value_type)) {
        return;
    }
    compiler->add_internal_error("nl3d::nlvm::CastExpression::computeConstRValue", location);
}
}
