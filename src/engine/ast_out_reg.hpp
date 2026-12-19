#pragma once

#include "engine/pixel_processor.hpp"
#include "engine/vector.hpp"

#include <cstdint>

namespace engine::pixelprocessor {
struct ParserImpl;

struct AstOutReg : AstObjectWithLine {
    std::int32_t width = 0;
    std::int32_t register_index = 0;
    std::int32_t mask = 0;

    void emit_load(ParserImpl* parser, Program* program) const;
    void emit_store(std::int32_t width, ParserImpl* parser, Program* program) const;
};
}
