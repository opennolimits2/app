#pragma once

#include "engine/bison_grammar.hpp"
#include "engine/flex_lexer.hpp"
#include "engine/lowlevelshader/low_level_shader_parser.hpp"
#include "engine/nlvm/parser_location.hpp"
#include "engine/pixel_processor.hpp"
#include "engine/pixel_processor_flex_lexer.hpp"
#include "engine/vector.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace engine::pixelprocessor {
struct ParserImpl;

struct PixelProcessorScanner : ScannerBase<PixelProcessorFlexLexer> {
    ParserValue value{};
    nlvm::ParserLocation location = {.first_line = 1, .first_column = 1, .last_line = 1, .last_column = 1};
    ParserImpl* parser = nullptr;

    PixelProcessorScanner();

    std::int32_t scan() override;
    std::optional<std::int32_t> run_action(std::int32_t action);

    std::int32_t wrap() override;
    std::int32_t read_input(char* buffer, std::int32_t size) override;
    void write_output(char const* buffer, std::int32_t size) override;
    void report_lexer_error(char const* message) override;
    void update_location(char const* text, std::size_t length);
    char const* intern_token(char const* text, std::size_t length);
};
}
