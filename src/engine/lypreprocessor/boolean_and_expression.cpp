#include "engine/lypreprocessor/boolean_and_expression.hpp"

#include "engine/lypreprocessor/binary_expression.hpp"
#include "engine/lypreprocessor/expression.hpp"

#include <cstdint>
#include <string>

namespace engine::lypreprocessor {
std::int32_t BooleanAndExpression::evaluate(std::string& error) const {
    auto value = left->evaluate(error);
    if (value == 0) {
        return value;
    }
    return right->evaluate(error) != 0;
}
}
