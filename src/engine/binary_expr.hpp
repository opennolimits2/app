#pragma once

#include "engine/pixel_processor.hpp"
#include "engine/vector.hpp"

#include <cstdint>

namespace engine::pixelprocessor {
struct ParserImpl;

struct BinaryExpr : AstExpr {
    AstExpr* left = nullptr;
    AstExpr* right = nullptr;
    std::int32_t left_width = 0;
    std::int32_t right_width = 0;
    char operation = '\0';

    std::int32_t resolve_width(ParserImpl* parser) override;
    void emit(std::int32_t width, ParserImpl* parser, Program* program) const override;
};
}
