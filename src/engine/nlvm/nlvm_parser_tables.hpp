#pragma once

#include <cstdint>

namespace engine::nlvm {

struct NlvmParserTables {
    std::int16_t const* actions;
    std::int16_t const* default_rules;
    std::int8_t const* rule_lengths;
    std::int8_t const* translations;
    std::int16_t const* checks;
    std::int16_t const* entries;
    std::uint8_t const* rule_symbols;
    std::int16_t const* goto_offsets;
    std::int16_t const* default_gotos;

    static NlvmParserTables const& instance();
};

}
