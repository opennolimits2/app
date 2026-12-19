#pragma once

#include "engine/file_path.hpp"

#include <cstdint>
#include <vector>

namespace engine::gui {
struct SkinCondition {
    std::int32_t state = 0;
    std::uint8_t negated = 0;

    bool operator==(SkinCondition const& other) const;

    static bool read_conditions(char const* text, std::vector<SkinCondition>& conditions);

private:
    static bool is_three_letter_word(char const* text, std::int32_t start, char const* word);
};
}
