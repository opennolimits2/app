#include "engine/lypreprocessor/unary_expression.hpp"

#include "engine/lypreprocessor/expression.hpp"

#include <cstdint>
#include <string>

namespace engine::lypreprocessor {
UnaryExpression::UnaryExpression(char operation, Expression const* operand) : operand(operand), operation(operation) {}

std::int32_t UnaryExpression::evaluate(std::string& error) const {
    auto value = operand->evaluate(error);
    if (operation == '-') {
        return static_cast<std::int32_t>(0u - static_cast<std::uint32_t>(value));
    }
    if (operation == '!') {
        return value == 0;
    }
    if (error.empty()) {
        error = "unknown unary op";
    }
    return 0;
}
}
