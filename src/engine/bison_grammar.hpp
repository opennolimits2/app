#pragma once

#include "engine/nlvm/parser_location.hpp"
#include "engine/nlvm/nlvm_parser.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {
enum class BisonResult : std::int32_t;

struct BisonGrammar {
    std::int32_t final_state = 0;
    std::int32_t last_table_index = 0;
    std::int32_t default_action = 0;
    std::int32_t token_symbol_count = 0;
    std::int32_t maximum_token = 0;

    template <typename Value, typename State, typename Tables, typename Scan, typename Reduce, typename Report>
    BisonResult run_bison_grammar(Tables const& tables, Scan&& scan, Reduce&& reduce, Report&& report) const;
};

struct BisonTables {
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

enum class BisonResult : std::int32_t {
    accepted = 0,
    aborted = 1,
    exhausted = 2,
};

inline constexpr std::size_t BISON_INITIAL_STACK_DEPTH = 200;
inline constexpr std::size_t BISON_MAXIMUM_STACK_DEPTH = 10000;
inline constexpr std::int32_t BISON_EMPTY_TOKEN = -2;
inline constexpr std::int32_t BISON_END_OF_INPUT = 0;
inline constexpr std::int32_t BISON_ERROR_TOKEN = 0x100;

template <typename Value, typename State, typename Tables, typename Scan, typename Reduce, typename Report>
BisonResult BisonGrammar::run_bison_grammar(Tables const& tables, Scan&& scan, Reduce&& reduce, Report&& report) const {
    auto depth = BISON_INITIAL_STACK_DEPTH;
    std::vector<State> states(depth);
    std::vector<Value> values(depth);
    std::vector<nlvm::ParserLocation> locations(depth);
    Value token_value{};
    nlvm::ParserLocation token_location = {.first_line = 1, .first_column = 1, .last_line = 1, .last_column = 1};
    locations[0] = token_location;
    std::size_t top = 0;
    std::int32_t state = 0;
    auto token = BISON_EMPTY_TOKEN;
    for (;;) {
        states[top] = static_cast<State>(state);
        if (top >= depth - 1) {
            if (depth >= BISON_MAXIMUM_STACK_DEPTH) {
                report(token_location, "memory exhausted");
                return BisonResult::exhausted;
            }
            depth = std::min(depth * 2, BISON_MAXIMUM_STACK_DEPTH);
            states.resize(depth);
            values.resize(depth);
            locations.resize(depth);
            if (depth <= top + 1) {
                return BisonResult::aborted;
            }
        }
        if (state == final_state) {
            return BisonResult::accepted;
        }
        auto rule = std::int32_t{tables.default_rules[state]};
        auto const action = std::int32_t{tables.actions[state]};
        auto reduces_from_table = false;
        if (action != default_action) {
            if (token == BISON_EMPTY_TOKEN) {
                token = scan(token_value, token_location);
            }
            auto symbol = BISON_END_OF_INPUT;
            if (token <= BISON_END_OF_INPUT) {
                token = BISON_END_OF_INPUT;
            } else if (token == BISON_ERROR_TOKEN) {
                return BisonResult::aborted;
            } else {
                symbol = token <= maximum_token ? std::int32_t{tables.translations[token]} : 2;
            }
            auto const index = action + symbol;
            if (index >= 0 && index <= last_table_index && tables.checks[index] == symbol) {
                auto const entry = std::int32_t{tables.entries[index]};
                if (entry > 0) {
                    state = entry;
                    ++top;
                    values[top] = token_value;
                    locations[top] = token_location;
                    token = BISON_EMPTY_TOKEN;
                    continue;
                }
                rule = -entry;
                reduces_from_table = true;
            }
        }
        if (!reduces_from_table && rule == 0) {
            report(token_location, "syntax error");
            return BisonResult::aborted;
        }
        auto const length = static_cast<std::size_t>(tables.rule_lengths[rule]);
        auto result = values[top + 1 - length];
        auto const result_location = nlvm::reduced_location(locations, top, length);
        reduce(rule, result, &values[top], &locations[top]);
        top -= length;
        ++top;
        values[top] = result;
        locations[top] = result_location;
        auto const symbol = std::int32_t{tables.rule_symbols[rule]} - token_symbol_count;
        auto const exposed = states[top - 1];
        auto const goto_index = std::int32_t{tables.goto_offsets[symbol]} + exposed;
        state = goto_index >= 0 && goto_index <= last_table_index && tables.checks[goto_index] == exposed
                    ? std::int32_t{tables.entries[goto_index]}
                    : std::int32_t{tables.default_gotos[symbol]};
    }
}

}
