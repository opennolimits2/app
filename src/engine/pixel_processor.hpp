#pragma once

#include "engine/bison_grammar.hpp"
#include "engine/flex_lexer.hpp"
#include "engine/lowlevelshader/low_level_shader_parser.hpp"
#include "engine/lowlevelshader/simple_string_parser.hpp"
#include "engine/nlvm/parser_location.hpp"
#include "engine/shader_core.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iosfwd>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace engine {

struct JobState;

}

namespace engine::pixelprocessor {

struct ParserImpl;
struct ParserInterface;
struct PixelProcessorScanner;

using PixelSampler = std::function<Vector4<float>(std::uint32_t, std::uint64_t)>;

enum class RegisterBank : std::int32_t {
    input = 0,
    output = 1,
};

enum class Instruction : std::uint8_t {
    push_constant,
    push_channel,
    push_output,
    store_output,
    swizzle_copy,
    swizzle_in_place,
    copy_first_to_second,
    combine_two,
    spread_first,
    combine_three,
    spread_first_to_all,
    combine_four,
    add,
    subtract,
    multiply,
    divide,
    negate,
    saturate,
    saturate_scalar,
    square,
    square_root,
    minimum,
    maximum,
    power,
    power_scalar,
    linear_interpolate,
    end,
};

struct ProgramState {
    std::array<float, 4> output{};
    std::vector<std::array<float, 4>> stack;
};

struct Program {
    std::vector<std::uint8_t> instructions;
    std::uint64_t stack_size = 0;

    void run(ProgramState& state, std::uint64_t pixel_index, PixelSampler const& sampler) const;
    void emit_instruction_byte(std::uint8_t value);
    void emit_spread(std::int32_t count);
};

struct AstObject {
    virtual ~AstObject() = default;
};

struct AstStmt;

struct AstObjectWithLine : AstObject {
    std::int32_t line = 0;
};

struct AstExpr : AstObjectWithLine {
    virtual std::int32_t resolve_width(ParserImpl* parser) = 0;
    virtual void emit(std::int32_t width, ParserImpl* parser, Program* program) const = 0;
};

struct AstStmt : AstObjectWithLine {
    virtual void emit(ParserImpl* parser, Program* program) = 0;
};

struct AstParamList;

struct AstParamList : AstObject {
    std::vector<AstExpr*> parameters;

    ~AstParamList() override;
};

struct ParserValue {
    std::int32_t integer = 0;
    double number = 0.0;
    char const* text = nullptr;
    AstStmt* statement = nullptr;
    AstExpr* expression = nullptr;
    AstParamList* parameters = nullptr;
};

struct GrammarTables {
    std::int8_t const* actions = nullptr;
    std::int8_t const* translations = nullptr;
    std::int8_t const* checks = nullptr;
    std::int8_t const* entries = nullptr;
    std::int8_t const* default_rules = nullptr;
    std::int8_t const* rule_lengths = nullptr;
    std::int8_t const* rule_symbols = nullptr;
    std::int8_t const* goto_offsets = nullptr;
    std::int8_t const* default_gotos = nullptr;
};

void emit_float(Program* program, float value);

GrammarTables const& grammar_tables();
FlexTables const& scanner_tables();

}
