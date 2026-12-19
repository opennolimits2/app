#pragma once

#include "engine/flex_lexer.hpp"
#include "engine/nlvm/parser_context.hpp"
#include "engine/nlvm/parser_location.hpp"
#include "engine/nlvm/vm_flex_lexer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace engine::nlvm {
struct Scanner : NLVMFlexLexer {
    Symbol* token_symbol = nullptr;
    ParserLocation token_location = {.first_line = 1, .first_column = 0, .last_line = 0, .last_column = 0};
    ParserContext* context = nullptr;
    std::int32_t line = 1;
    std::int32_t column = 1;

    Scanner();

    std::int32_t scan() override;
    std::optional<std::int32_t> run_action(std::int32_t action);

    void update_location(char const* text, std::size_t length);
    static FlexTables const& tables();
    Symbol* intern_token(char const* text, std::size_t length);
    void report_reserved_word(char const* text);
    void set_documented(bool documented);
    void skip_comment();
    void read_documentation_comment();
    void report_unterminated_comment();
    void advance_position(std::int32_t character);
    std::int32_t wrap() override;
    std::int32_t read_input(char* buffer, std::int32_t size) override;
    void write_output(char const* text, std::int32_t length) override;
    void report_lexer_error(char const* message) override;
};
}
