#include "engine/nlvm/constant_string_expression_view.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nesting_scope.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <array>
#include <string>

namespace engine::nlvm {
ConstantStringExpressionView::ConstantStringExpressionView(SourceLocation const& location, Symbol* initial_symbol)
    : ExpressionView(location), symbol(IntrusivePointer<Symbol>::retained(initial_symbol)) {}

bool ConstantStringExpressionView::check_rvalue(Compiler* compiler) {
    if (is_value) {
        return true;
    }
    NestingScope scope(compiler);
    if (!scope.within_limit(&location)) {
        return false;
    }
    std::string text = symbol->name;
    if (text.size() <= 1) {
        compiler->add_internal_error("invalid const string", location);
        return is_value;
    }
    text.erase(text.size() - 1, 1);
    text.erase(0, 1);
    if (compiler->unescape_literal(location, text.c_str(), &value)) {
        is_value = true;
        value_type.set_descriptor(compiler->string_class_name);
        checked = true;
    }
    return is_value;
}

void ConstantStringExpressionView::compute_constant_value(Compiler*, ConstantValue* constant) const {
    constant->number.integer = 2;
    constant->text = value;
}

bool ConstantStringExpressionView::generate_push_value_code(Compiler*, Assembler* assembler) const {
    if (!is_value) {
        return false;
    }
    return assembler->add_push_string(value, location);
}
}
