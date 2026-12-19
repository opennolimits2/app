#include "engine/gui/skin_condition.hpp"

#include "engine/gui/gui.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace engine::gui {
namespace {
enum class ConditionReading {
    before_state,
    state,
    before_conjunction,
    conjunction,
};
}

bool SkinCondition::is_three_letter_word(char const* text, std::int32_t start, char const* word) {
    auto const* token = text + start;
    return token[0] == word[0] && token[1] == word[1] && token[2] == word[2];
}

bool SkinCondition::read_conditions(char const* text, std::vector<SkinCondition>& conditions) {
    SkinCondition condition;
    auto const parse_state_name = [text](std::int32_t offset, std::int32_t length, std::int32_t* found_state) {
        struct NamedState {
            char const* name;
            std::int32_t state;
        };
        static constexpr std::array NAMED_STATES = {
            NamedState{.name = "ENABLED", .state = static_cast<std::int32_t>(State::enabled)},
            NamedState{.name = "DISABLED", .state = static_cast<std::int32_t>(State::disabled)},
            NamedState{.name = "ACTIVE", .state = static_cast<std::int32_t>(State::active)},
            NamedState{.name = "INACTIVE", .state = static_cast<std::int32_t>(State::inactive)},
            NamedState{.name = "MOUSE_OVER", .state = static_cast<std::int32_t>(State::mouse_over)},
            NamedState{.name = "PRESSED", .state = static_cast<std::int32_t>(State::pressed)},
            NamedState{.name = "DEFAULT", .state = static_cast<std::int32_t>(State::default_button)},
            NamedState{.name = "SELECTED", .state = static_cast<std::int32_t>(State::selected)},
            NamedState{.name = "FOCUSED", .state = static_cast<std::int32_t>(State::focused)},
            NamedState{.name = "LINEARBLENDING", .state = static_cast<std::int32_t>(State::linear_blending)},
            NamedState{.name = "WINDOW_SHADOWS", .state = static_cast<std::int32_t>(State::window_shadows)},
        };
        auto const* start = text + offset;
        auto const compared = static_cast<std::size_t>(static_cast<std::int64_t>(length));
        for (auto const& named_state : NAMED_STATES) {
            if (std::strncmp(start, named_state.name, compared) == 0 && named_state.name[compared] == 0) {
                *found_state = named_state.state;
                return true;
            }
        }
        return false;
    };
    if (text[0] == 0) {
        return false;
    }
    auto reading = ConditionReading::before_state;
    std::uint8_t negated = 0;
    std::int32_t token_start = 0;
    std::int32_t token_length = 0;
    for (std::size_t index = 0; text[index] != 0; ++index) {
        auto const separator = static_cast<std::uint8_t>(text[index]) <= ' ';
        switch (reading) {
        case ConditionReading::before_state:
            if (!separator) {
                token_length = 1;
                token_start = static_cast<std::int32_t>(index);
                reading = ConditionReading::state;
            }
            break;
        case ConditionReading::state:
            if (!separator) {
                ++token_length;
                break;
            }
            if (token_length == 3 && is_three_letter_word(text, token_start, "not")) {
                token_length = 0;
                token_start = 0;
                reading = ConditionReading::before_state;
                negated ^= 1;
                condition.negated = negated;
                break;
            }
            if (token_length == 3 && is_three_letter_word(text, token_start, "and")) {
                return false;
            }
            if (!parse_state_name(token_start, token_length, &condition.state)) {
                return false;
            }
            conditions.push_back(condition);
            negated = 0;
            token_length = 0;
            token_start = 0;
            condition.negated = 0;
            reading = ConditionReading::before_conjunction;
            break;
        case ConditionReading::before_conjunction:
            if (!separator) {
                token_length = 1;
                token_start = static_cast<std::int32_t>(index);
                reading = ConditionReading::conjunction;
            }
            break;
        case ConditionReading::conjunction:
            if (!separator) {
                ++token_length;
                break;
            }
            if (token_length != 3 || !is_three_letter_word(text, token_start, "and")) {
                return false;
            }
            reading = ConditionReading::before_state;
            break;
        }
    }
    if (reading == ConditionReading::before_conjunction) {
        return true;
    }
    if (reading != ConditionReading::state) {
        return false;
    }
    if (token_length == 3 && is_three_letter_word(text, token_start, "not")) {
        return false;
    }
    if (!parse_state_name(token_start, token_length, &condition.state)) {
        return false;
    }
    conditions.push_back(condition);
    return true;
}

bool SkinCondition::operator==(SkinCondition const& other) const {
    return state == other.state && negated == other.negated;
}
}
