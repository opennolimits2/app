#pragma once

#include <cstdint>
#include <string>

namespace engine::lypreprocessor {
struct Expression {
    virtual ~Expression() = default;

    virtual std::int32_t evaluate(std::string& error) const = 0;
};
}
