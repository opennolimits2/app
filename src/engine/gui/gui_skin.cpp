#include "engine/gui/gui_skin.hpp"

#include "engine/gui/gui.hpp"
#include "engine/gui/gui_state.hpp"
#include "engine/gui/skin_condition.hpp"
#include "engine/text_format.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace engine::gui {

namespace {

bool hexadecimal_digit(std::uint8_t character, std::uint8_t& digit) {
    if (static_cast<std::uint8_t>(character - '0') <= 9) {
        digit = static_cast<std::uint8_t>(character - '0');
        return true;
    }
    if (static_cast<std::uint8_t>(character - 'a') <= 5) {
        digit = static_cast<std::uint8_t>(character - 'a' + 10);
        return true;
    }
    if (static_cast<std::uint8_t>(character - 'A') <= 5) {
        digit = static_cast<std::uint8_t>(character - 'A' + 10);
        return true;
    }
    return false;
}

}

bool parse_color_code(std::string const& text, std::uint32_t* color) {
    auto const size = text.size();
    if (size != 7 && size != 9) {
        return false;
    }
    auto const* characters = text.data();
    if (characters[0] != '#') {
        return false;
    }
    std::array<std::uint32_t, 4> channels{0, 0, 0, 0xff};
    auto const count = size == 9 ? 4u : 3u;
    for (std::uint32_t index = 0; index < count; ++index) {
        std::uint8_t high = 0;
        std::uint8_t low = 0;
        if (!hexadecimal_digit(static_cast<std::uint8_t>(characters[index * 2 + 1]), high)) {
            return false;
        }
        if (!hexadecimal_digit(static_cast<std::uint8_t>(characters[index * 2 + 2]), low)) {
            return false;
        }
        channels[index] = static_cast<std::uint32_t>(high << 4 | low);
    }
    *color = channels[0] | channels[1] << 8 | channels[2] << 16 | channels[3] << 24;
    return true;
}

std::string parse_skin_condition(char const* text, std::vector<SkinCondition>* conditions) {
    std::string error;
    conditions->clear();
    if (!SkinCondition::read_conditions(text, *conditions)) {
        format_text(error, "Unknown condition: %s", text);
    }
    return error;
}

bool find_skin_color(Skin const* skin, char const* color_name, std::uint32_t* color) {
    if (skin == nullptr) {
        return false;
    }
    return skin->find_color(color_name, color);
}

bool is_dark_skin() {
    auto const* state = GuiState::instance();
    if (state == nullptr) {
        return false;
    }
    auto const* current_skin = state->skin.get();
    if (current_skin == nullptr) {
        return false;
    }
    return current_skin->skin_data()->name == "dark";
}
}
