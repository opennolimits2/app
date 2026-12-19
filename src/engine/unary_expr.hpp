#pragma once

#include "engine/pixel_processor.hpp"
#include "engine/vector.hpp"

#include <cstdint>

namespace engine::pixelprocessor {
struct ParserImpl;

struct UnaryExpr : AstExpr {
    AstExpr* operand = nullptr;
    std::uint8_t operation = 0;

    std::int32_t resolve_width(ParserImpl* parser) override;
    void emit(std::int32_t width, ParserImpl* parser, Program* program) const override;
};
}
