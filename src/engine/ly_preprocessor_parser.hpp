#pragma once

#include "engine/file_path.hpp"
#include "engine/flex_lexer.hpp"
#include "engine/lowlevelshader/simple_string_parser.hpp"
#include "engine/lypreprocessor/expression.hpp"
#include "engine/nlvm/parser_location.hpp"

#include <cstddef>
#include <cstdint>
#include <istream>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <vector>

namespace engine {

struct LYPreprocessorGrammarTables;
struct LYPreprocessorParserImpl;

struct LYPreprocessorParserValue {
    std::int32_t integer = 0;
    lypreprocessor::Expression const* expression = nullptr;
};

struct LYPreprocessorGrammarTables {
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

}
