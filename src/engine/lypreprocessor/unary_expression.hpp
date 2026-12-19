#pragma once

#include "engine/lypreprocessor/expression.hpp"

#include <cstdint>
#include <string>

namespace engine::lypreprocessor {
struct UnaryExpression : Expression {
    UnaryExpression(char operation, Expression const* operand);

    Expression const* operand = nullptr;
    char operation = 0;

    std::int32_t evaluate(std::string& error) const override;
};
}
