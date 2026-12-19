#pragma once

#include "engine/bison_grammar.hpp"
#include "engine/nlvm/nlvm_parser.hpp"
#include "engine/pixel_processor.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace engine::pixelprocessor {
struct ParserImpl;
struct AstParamList;

struct FunctionExpr : AstExpr {
    std::string name;
    std::array<std::int32_t, 4> parameter_widths{};
    AstParamList* parameters = nullptr;

    std::int32_t resolve_width(ParserImpl* parser) override;
    void emit(std::int32_t width, ParserImpl* parser, Program* program) const override;
};
}
