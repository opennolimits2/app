#include "engine/lypreprocessor/const_int_expression.hpp"

#include <cstdint>
#include <string>

namespace engine::lypreprocessor {
ConstIntExpression::ConstIntExpression(std::int32_t value) : value(value) {}

std::int32_t ConstIntExpression::evaluate(std::string&) const {
    return value;
}
}
