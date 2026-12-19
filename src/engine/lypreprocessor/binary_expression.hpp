#pragma once

#include "engine/lypreprocessor/expression.hpp"

namespace engine::lypreprocessor {
struct BinaryExpression : Expression {
    BinaryExpression(Expression const* left, Expression const* right);

    Expression const* left = nullptr;
    Expression const* right = nullptr;
};
}
