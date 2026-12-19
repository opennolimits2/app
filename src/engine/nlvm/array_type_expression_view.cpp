#include "engine/nlvm/array_type_expression_view.hpp"

#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/expression_view.hpp"
#include "engine/nlvm/nesting_scope.hpp"

#include <cstdint>

namespace engine::nlvm {
ArrayTypeExpressionView::ArrayTypeExpressionView(SourceLocation const& location, ExpressionView* element_type_value, std::int32_t dimension_count_value)
    : ExpressionView(location), element_type(element_type_value), dimension_count(dimension_count_value) {
}

bool ArrayTypeExpressionView::requires_this() const {
    return element_type->requires_this();
}

bool ArrayTypeExpressionView::check_type(Compiler* compiler) {
    if (resolved) {
        return true;
    }
    if (element_type->check_type(compiler) &&
        compiler->resolve_declared_type(&location, &element_type->value_type, dimension_count, &value_type)) {
        resolved = true;
    }
    return resolved;
}

bool ArrayTypeExpressionView::check_rvalue(Compiler* compiler) {
    if (is_value) {
        return true;
    }
    NestingScope scope(compiler);
    if (!scope.within_limit(&location)) {
        return false;
    }
    if (element_type->check_rvalue(compiler) &&
        compiler->resolve_declared_type(&location, &element_type->value_type, dimension_count, &value_type)) {
        is_value = true;
    }
    return is_value;
}
}
