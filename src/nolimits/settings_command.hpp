#pragma once

#include "engine/color.hpp"
#include "engine/file_path.hpp"
#include "engine/mouse_button.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
using engine::MouseButton;

struct SettingsCommand {
    std::string name;
    std::string property_key;
    std::uint8_t identifier = 0;
    std::uint8_t key = 0;
    std::uint8_t second_key = 0;
    MouseButton button = MouseButton::none;
    std::uint8_t default_key = 0;
    std::uint8_t default_second_key = 0;
    MouseButton default_button = MouseButton::none;
    std::uint8_t flags = 0;

    void clear_keys();
    void add_key(std::uint8_t added_key);
    void input_text(std::string& text, bool mark_unassigned) const;
    void restore_default_key(std::vector<SettingsCommand> const& commands, std::uint8_t restored_key);
    void release_key(std::uint8_t released);
    void clear_collision(std::uint8_t code, bool& changed);
};
}
