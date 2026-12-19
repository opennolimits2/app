#include "engine/nlvm/constant_bool_expression_view.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <cstdint>

namespace engine::nlvm {
ConstantBoolExpressionView::ConstantBoolExpressionView(SourceLocation const& location, std::uint8_t initial_value)
    : ExpressionView(location), value(initial_value) {
}

bool ConstantBoolExpressionView::check(Compiler* compiler) {
    if (checked) {
        return true;
    }
    if (is_value) {
        return false;
    }
    is_value = true;
    value_type.set_descriptor(compiler->boolean_type_name);
    checked = true;
    return true;
}

bool ConstantBoolExpressionView::check_rvalue(Compiler* compiler) {
    if (is_value) {
        return true;
    }
    is_value = true;
    value_type.set_descriptor(compiler->boolean_type_name);
    checked = true;
    return is_value;
}

void ConstantBoolExpressionView::compute_constant_value(Compiler*, ConstantValue* constant) const {
    constant->number.integer = value;
}

bool ConstantBoolExpressionView::generate_push_value_code(Compiler*, Assembler* assembler) const {
    assembler->add_push_int(value, location);
    return true;
}
}
