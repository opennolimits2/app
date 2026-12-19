#include "engine/shader_flex_lexer.hpp"
#include "engine/shader_scanner.hpp"

#include "engine/string_tools.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>

namespace engine {
namespace {
constexpr std::int32_t end_of_input_action = 31;
constexpr std::int32_t NUMBER_TOKEN = 0x10a;
constexpr std::int32_t IDENTIFIER_TOKEN = 0x10f;
constexpr std::size_t ENTITY_PREFIX_LENGTH = 6;
constexpr std::size_t REGISTER_PREFIX_LENGTH = 3;

enum class RuleType : std::uint8_t {
    unused,
    token,
    entity,
    texture,
    temporary,
    number,
    integer,
    identifier,
    comment,
    skip,
    syntax_error,
    echo,
};

struct ScannerRule {
    RuleType type = RuleType::unused;
    std::int16_t token = 0;
};

constexpr std::array<ScannerRule, 30> SCANNER_RULES = [] {
    std::array<ScannerRule, 30> rules{};
    constexpr std::array<std::int16_t, 11> LEADING_TOKENS = {'{', '}', '(', ')', '=', ',', '.', ';', 0x102, 0x103, 0x104};
    for (std::size_t index = 0; index < LEADING_TOKENS.size(); ++index) {
        rules[index + 1] = {.type = RuleType::token, .token = LEADING_TOKENS[index]};
    }
    rules[12] = {.type = RuleType::entity, .token = 0x10c};
    constexpr std::array<std::int16_t, 5> KEYWORD_TOKENS = {0x105, 0x106, 0x107, 0x108, 0x109};
    for (std::size_t index = 0; index < KEYWORD_TOKENS.size(); ++index) {
        rules[index + 13] = {.type = RuleType::token, .token = KEYWORD_TOKENS[index]};
    }
    rules[18] = {.type = RuleType::texture, .token = 0x10e};
    rules[19] = {.type = RuleType::temporary, .token = 0x10d};
    rules[20] = {.type = RuleType::number, .token = NUMBER_TOKEN};
    rules[21] = {.type = RuleType::number, .token = NUMBER_TOKEN};
    rules[22] = {.type = RuleType::integer, .token = 0x10b};
    rules[23] = {.type = RuleType::skip};
    rules[24] = {.type = RuleType::comment};
    rules[25] = {.type = RuleType::identifier, .token = IDENTIFIER_TOKEN};
    rules[26] = {.type = RuleType::skip};
    rules[27] = {.type = RuleType::skip};
    rules[28] = {.type = RuleType::syntax_error};
    rules[29] = {.type = RuleType::echo};
    return rules;
}();
}

std::int32_t ShaderScanner::scan() {
    return FlexLexer::scan(shader_scanner_tables(), [this](std::int32_t action) { return run_action(action); });
}

std::optional<std::int32_t> ShaderScanner::run_action(std::int32_t action) {
    if (action == end_of_input_action) {
        return 0;
    }
    auto const rule = action > 0 && action < static_cast<std::int32_t>(SCANNER_RULES.size()) ? SCANNER_RULES[static_cast<std::size_t>(action)]
                                                                                               : ScannerRule{};
    switch (rule.type) {
    case RuleType::unused:
        report_lexer_error("fatal flex scanner internal error--no action found");
        return std::nullopt;
    case RuleType::skip:
        return std::nullopt;
    case RuleType::comment:
        skip_comment_until('*', '/');
        return std::nullopt;
    case RuleType::syntax_error:
        report_lexer_error("Syntax error");
        return std::nullopt;
    case RuleType::echo:
        write_output(text, length);
        return std::nullopt;
    default:
        break;
    }
    update_location(text, static_cast<std::size_t>(length));
    switch (rule.type) {
    case RuleType::entity:
        value.integer = std::atoi(text + ENTITY_PREFIX_LENGTH);
        break;
    case RuleType::texture:
    case RuleType::temporary:
        value.integer = std::atoi(text + REGISTER_PREFIX_LENGTH);
        break;
    case RuleType::number:
        value.number = static_cast<float>(to_classic_double(text));
        break;
    case RuleType::integer:
        value.integer = std::atoi(text);
        break;
    case RuleType::identifier:
        value.identifier = shader_parser->intern_text(text, static_cast<std::size_t>(length), false);
        break;
    default:
        break;
    }
    return rule.token;
}

std::int32_t ShaderScanner::wrap() {
    return 1;
}

std::int32_t ShaderScanner::read_input(char* buffer, std::int32_t size) {
    return shader_parser->read_input(buffer, size);
}

void ShaderScanner::write_output(char const*, std::int32_t) {}

void ShaderScanner::report_lexer_error(char const* message) {
    lowlevelshader::parser::ParserLocation const error_location = {.line = line, .source_index = shader_parser->source_index};
    shader_parser->record_error(&error_location, message);
}

void ShaderScanner::update_location(char const*, std::size_t) {
    location.first_line = line;
    location.first_column = 0;
}

ShaderScanner::ShaderScanner() : ScannerBase(nullptr, nullptr) {}

std::array<std::int32_t, 30> const& shader_scanner_end_of_line_rules() {
    static constexpr std::array<std::int32_t, 30> rules = [] {
        std::array<std::int32_t, 30> flags{};
        flags[26] = 1;
        return flags;
    }();
    return rules;
}

}
