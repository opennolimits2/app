#include "engine/nlvm/constant_float_expression_view.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"

namespace engine::nlvm {
ConstantFloatExpressionView::ConstantFloatExpressionView(SourceLocation const& location, Symbol* initial_symbol)
    : ExpressionView(location), symbol(IntrusivePointer<Symbol>::retained(initial_symbol)) {}

bool ConstantFloatExpressionView::check(Compiler* compiler) {
    if (checked) {
        return checked;
    }
    if (resolve_failed) {
        return checked;
    }
    if (check_rvalue(compiler)) {
        return checked;
    }
    resolve_failed = true;
    return checked;
}

void ConstantFloatExpressionView::compute_constant_value(Compiler*, ConstantValue* constant) const {
    if (single_precision) {
        constant->number.single = static_cast<float>(value);
        return;
    }
    constant->number.wide = value;
}

bool ConstantFloatExpressionView::generate_push_value_code(Compiler*, Assembler* assembler) const {
    if (!is_value) {
        return false;
    }
    if (single_precision) {
        return assembler->add_push_float(static_cast<float>(value), location);
    }
    return assembler->add_push_double(value, location);
}
}
