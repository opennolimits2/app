#pragma once

#include "engine/lypreprocessor/binary_expression.hpp"

#include <cstdint>
#include <string>

namespace engine::lypreprocessor {
struct BooleanAndExpression : BinaryExpression {
    using BinaryExpression::BinaryExpression;

    std::int32_t evaluate(std::string& error) const override;
};
}
