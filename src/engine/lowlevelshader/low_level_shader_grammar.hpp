#pragma once

#include "engine/lowlevelshader/low_level_shader_parser.hpp"

#include <cstdint>

namespace engine::lowlevelshader {

struct LowLevelGrammarTables {
    std::int16_t const* actions = nullptr;
    std::int8_t const* translations = nullptr;
    std::int16_t const* checks = nullptr;
    std::int16_t const* entries = nullptr;
    std::uint8_t const* default_rules = nullptr;
    std::int8_t const* rule_lengths = nullptr;
    std::int8_t const* rule_symbols = nullptr;
    std::int16_t const* goto_offsets = nullptr;
    std::int16_t const* default_gotos = nullptr;
};

LowLevelGrammarTables const& low_level_grammar_tables();

}
