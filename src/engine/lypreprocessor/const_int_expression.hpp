#pragma once

#include "engine/lypreprocessor/expression.hpp"

#include <cstdint>
#include <string>

namespace engine::lypreprocessor {
struct ConstIntExpression : Expression {
    explicit ConstIntExpression(std::int32_t value);

    std::int32_t value = 0;

    std::int32_t evaluate(std::string& error) const override;
};
}
