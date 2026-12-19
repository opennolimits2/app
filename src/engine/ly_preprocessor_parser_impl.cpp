#include "engine/ly_preprocessor_parser_impl.hpp"

#include "engine/bison_grammar.hpp"
#include "engine/ly_preprocessor_parser.hpp"
#include "engine/ly_preprocessor_scanner.hpp"
#include "engine/preprocessor/preprocessor.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <string>

namespace engine {
namespace {
constexpr BisonGrammar LY_PREPROCESSOR_GRAMMAR = {
    .final_state = 22,
    .last_table_index = 39,
    .default_action = -23,
    .token_symbol_count = 21,
    .maximum_token = 265,
};
}

LYPreprocessorParserImpl::LYPreprocessorParserImpl() {
    reports_line = false;
}

LYPreprocessorParserImpl::~LYPreprocessorParserImpl() = default;

lypreprocessor::Expression const* LYPreprocessorParserImpl::parse(char const* text, FilePath const& path) {
    scanner_object.reset();
    result = nullptr;
    expressions.clear();
    scanner_object = std::make_unique<LYPreprocessorScanner>();
    scanner_object->parser = this;
    begin_input(text, path);
    auto const grammar_result = parse_ly_preprocessor_grammar();
    end_input();
    if (grammar_result != 0 || has_error) {
        return nullptr;
    }
    return result;
}

void LYPreprocessorParserImpl::report_error(std::int32_t line, char const* message) {
    lowlevelshader::parser::ParserLocation const location = {.line = line, .source_index = source_index};
    record_error(&location, message);
}

LYPreprocessorScanner* LYPreprocessorParserImpl::scanner() const {
    return scanner_object.get();
}

void LYPreprocessorParserImpl::set_result(lypreprocessor::Expression const* expression) {
    result = expression;
}

std::int32_t LYPreprocessorParserImpl::parse_ly_preprocessor_grammar() {
    struct BinaryOperation {
        std::int32_t rule = 0;
        char const* operation = nullptr;
    };
    static constexpr std::array BINARY_OPERATIONS = {
        BinaryOperation{.rule = 9, .operation = "=="},  BinaryOperation{.rule = 10, .operation = "!="}, BinaryOperation{.rule = 11, .operation = ">="},
        BinaryOperation{.rule = 12, .operation = "<="}, BinaryOperation{.rule = 13, .operation = "<"},  BinaryOperation{.rule = 14, .operation = ">"},
        BinaryOperation{.rule = 16, .operation = "+"},  BinaryOperation{.rule = 17, .operation = "-"},  BinaryOperation{.rule = 19, .operation = "*"},
        BinaryOperation{.rule = 20, .operation = "/"},  BinaryOperation{.rule = 21, .operation = "%"},
    };
    auto const grammar_result = LY_PREPROCESSOR_GRAMMAR.run_bison_grammar<LYPreprocessorParserValue, std::int8_t>(
        grammar_tables(),
        [&](LYPreprocessorParserValue& value, nlvm::ParserLocation& location) {
            auto& scanner = *this->scanner();
            auto const token = scanner.scan();
            value = scanner.value;
            location = scanner.location;
            return token;
        },
        [&](std::int32_t rule, LYPreprocessorParserValue& value, LYPreprocessorParserValue* values, nlvm::ParserLocation const*) {
            for (auto const& binary : BINARY_OPERATIONS) {
                if (binary.rule == rule) {
                    value.expression = LYPreprocessorParserImpl::create_binary_alu(values[-2].expression, binary.operation, values[0].expression);
                    return;
                }
            }
            switch (rule) {
            case 2:
                LYPreprocessorParserImpl::set_result(values[0].expression);
                break;
            case 5:
                value.expression = LYPreprocessorParserImpl::create_boolean_or(values[-2].expression, values[0].expression);
                break;
            case 7:
                value.expression = LYPreprocessorParserImpl::create_boolean_and(values[-2].expression, values[0].expression);
                break;
            case 23:
                value.expression = LYPreprocessorParserImpl::create_unary('!', values[0].expression);
                break;
            case 24:
                value = values[0];
                break;
            case 25:
                value.expression = LYPreprocessorParserImpl::create_unary('-', values[0].expression);
                break;
            case 26:
                value = values[-1];
                break;
            case 29:
                value.expression = LYPreprocessorParserImpl::create_const_int(0);
                break;
            case 30:
                value.expression = LYPreprocessorParserImpl::create_const_int(values[0].integer);
                break;
            default:
                break;
            }
        },
        [&](nlvm::ParserLocation const& location, char const* message) { LYPreprocessorParserImpl::report_error(location.first_line, message); });
    return static_cast<std::int32_t>(grammar_result);
}

namespace {
constexpr std::array<std::int8_t, 50> GRAMMAR_ACTIONS = {
    -6, -23, -23, -6, -6, -6, -6, 11, -23, 14, 16, 9, -8, 18, -23, -23, -23, -23, -23, -23, -23, 2, -23, -6,
    -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, -6, -23, 16, 9, -8, -8, -8, -8, -8, -8, 18, 18, -23,
    -23, -23,
};

constexpr std::array<std::int8_t, 266> GRAMMAR_TRANSLATIONS = {
    0, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
    2, 2, 2, 2, 2, 2, 2, 2, 2, 18, 2, 2, 2, 17, 2, 2, 19, 20, 15, 13, 2, 14, 2, 16,
    2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 11, 2, 12, 2, 2, 2, 2, 2, 2, 2, 2, 2,
    2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
    2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
    2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
    2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
    2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
    2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
    2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
    2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 1, 2, 3, 4, 5, 6, 7, 8,
    9, 10,
};

constexpr std::array<std::int8_t, 40> GRAMMAR_CHECKS = {
    3, 4, 5, 9, 10, 13, 14, 13, 14, 31, 32, 0, 18, 19, 5, 6, 7, 8, 4, 3, 11, 12, 20, 25,
    26, 27, 28, 29, 30, 6, 33, 34, 35, 15, 16, 17, 23, -1, -1, 24,
};

constexpr std::array<std::int8_t, 40> GRAMMAR_ENTRIES = {
    18, 19, 20, 1, 2, 31, 32, 3, 4, 45, 46, 22, 5, 6, 25, 26, 27, 28, 23, 24, 29, 30, 36, 39,
    40, 41, 42, 43, 44, 21, 47, 48, 49, 33, 34, 35, 37, 0, 0, 38,
};

constexpr std::array<std::int8_t, 50> GRAMMAR_DEFAULT_RULES = {
    0, 29, 30, 0, 0, 0, 0, 0, 2, 3, 4, 6, 8, 15, 18, 22, 27, 28, 24, 25, 23, 0, 1, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 26, 5, 7, 9, 10, 11, 12, 13, 14, 16, 17, 19,
    20, 21,
};

constexpr std::array<std::int8_t, 31> GRAMMAR_RULE_LENGTHS = {
    0, 2, 1, 1, 1, 3, 1, 3, 1, 3, 3, 3, 3, 3, 3, 1, 3, 3, 1, 3, 3, 3, 1, 2,
    2, 2, 3, 1, 1, 1, 1,
};

constexpr std::array<std::int8_t, 31> GRAMMAR_RULE_SYMBOLS = {
    0, 21, 22, 23, 24, 24, 25, 25, 26, 26, 26, 26, 26, 26, 26, 27, 27, 27, 28, 28, 28, 28, 29, 29,
    29, 29, 30, 30, 31, 31, 32,
};

constexpr std::array<std::int8_t, 12> GRAMMAR_GOTO_OFFSETS = {
    -23, -23, 23, -23, 13, 15, -2, -22, -3, -23, -23, -23,
};

constexpr std::array<std::int8_t, 12> GRAMMAR_DEFAULT_GOTOS = {
    0, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17,
};
}

LYPreprocessorGrammarTables const& LYPreprocessorParserImpl::grammar_tables() {
    static constexpr LYPreprocessorGrammarTables TABLES = {
        .actions = GRAMMAR_ACTIONS.data(),
        .translations = GRAMMAR_TRANSLATIONS.data(),
        .checks = GRAMMAR_CHECKS.data(),
        .entries = GRAMMAR_ENTRIES.data(),
        .default_rules = GRAMMAR_DEFAULT_RULES.data(),
        .rule_lengths = GRAMMAR_RULE_LENGTHS.data(),
        .rule_symbols = GRAMMAR_RULE_SYMBOLS.data(),
        .goto_offsets = GRAMMAR_GOTO_OFFSETS.data(),
        .default_gotos = GRAMMAR_DEFAULT_GOTOS.data(),
    };
    return TABLES;
}
}
