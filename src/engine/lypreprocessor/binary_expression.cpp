#include "engine/lypreprocessor/binary_expression.hpp"

#include "engine/lypreprocessor/expression.hpp"

namespace engine::lypreprocessor {
BinaryExpression::BinaryExpression(Expression const* left, Expression const* right) : left(left), right(right) {}
}
