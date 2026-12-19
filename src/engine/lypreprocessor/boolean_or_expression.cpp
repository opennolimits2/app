#include "engine/lypreprocessor/boolean_or_expression.hpp"

#include "engine/lypreprocessor/binary_expression.hpp"
#include "engine/lypreprocessor/expression.hpp"

#include <cstdint>
#include <string>

namespace engine::lypreprocessor {
std::int32_t BooleanOrExpression::evaluate(std::string& error) const {
    if (left->evaluate(error) != 0) {
        return 1;
    }
    return right->evaluate(error) != 0;
}
}
