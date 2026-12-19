#pragma once

#include "engine/lypreprocessor/binary_expression.hpp"
#include "engine/lypreprocessor/expression.hpp"

#include <cstdint>
#include <string>

namespace engine::lypreprocessor {
struct BinaryAluExpression : BinaryExpression {
    BinaryAluExpression(Expression const* left, char const* operation, Expression const* right);

    char const* operation = nullptr;

    std::int32_t evaluate(std::string& error) const override;
};
}
