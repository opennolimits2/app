#pragma once

#include "engine/bison_grammar.hpp"
#include "engine/nlvm/nlvm_parser.hpp"
#include "engine/pixel_processor.hpp"
#include "engine/shader_core.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace engine::pixelprocessor {
struct ParserImpl;

struct SwizzleExpr : AstExpr {
    std::string mask;
    AstExpr* expression = nullptr;
    std::int32_t source_dimension = 0;
    std::array<ShaderComponent, 4> swizzle{};
    std::uint8_t swizzle_dimension = 0;

    std::int32_t resolve_width(ParserImpl* parser) override;
    void emit(std::int32_t width, ParserImpl* parser, Program* program) const override;
};
}
