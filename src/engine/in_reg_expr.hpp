#pragma once

#include "engine/pixel_processor.hpp"
#include "engine/vector.hpp"

#include <cstdint>

namespace engine::pixelprocessor {
struct ParserImpl;

struct InRegExpr : AstExpr {
    RegisterBank source = RegisterBank::input;
    std::int32_t index = 0;

    std::int32_t resolve_width(ParserImpl* parser) override;
    void emit(std::int32_t width, ParserImpl* parser, Program* program) const override;
};
}
