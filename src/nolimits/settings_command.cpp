#include "nolimits/settings_command.hpp"

#include "engine/properties.hpp"
#include "nolimits/main.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/setup_dialog.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
void SettingsCommand::restore_default_key(std::vector<SettingsCommand> const& commands, std::uint8_t restored_key) {
    if (restored_key == 0 ||
        std::ranges::any_of(commands, [&](SettingsCommand const& other) { return other.key == restored_key || other.second_key == restored_key; })) {
        return;
    }
    auto const current_key = key;
    auto const current_second_key = second_key;
    if (current_key == restored_key || current_second_key == restored_key) {
        return;
    }
    if (current_key == 0) {
        key = restored_key;
        return;
    }
    if (current_second_key != 0) {
        key = current_second_key;
    }
    second_key = restored_key;
}

void SettingsCommand::release_key(std::uint8_t released) {
    if (second_key == released) {
        second_key = 0;
    }
    if (key == released) {
        key = second_key;
        second_key = 0;
    }
}

void SettingsCommand::clear_keys() {
    key = 0;
    second_key = 0;
    button = MouseButton::none;
}

void SettingsCommand::add_key(std::uint8_t added_key) {
    if (key == added_key || second_key == added_key) {
        return;
    }
    if (key == 0) {
        key = added_key;
        return;
    }
    if (second_key != 0) {
        key = second_key;
    }
    second_key = added_key;
}

namespace {
template <typename Code>
void assign_input_part(std::string& part, Code code, bool (*format_code)(Code, std::string&), char const* unknown) {
    if (code == Code{}) {
        part.clear();
        return;
    }
    if (!format_code(code, part)) {
        part.assign(unknown);
    }
}

void append_input_part(std::string& text, std::string const& part) {
    if (part.empty()) {
        return;
    }
    if (!text.empty()) {
        text.append(" or ");
    }
    text.append(part.data(), part.size());
}
}

void SettingsCommand::input_text(std::string& text, bool mark_unassigned) const {
    std::string part;
    text.clear();
    assign_input_part(part, key, &key_text, "Unknown Key");
    if (!part.empty()) {
        text = part;
    }
    assign_input_part(part, second_key, &key_text, "Unknown Key");
    append_input_part(text, part);
    assign_input_part(part, button, &button_text, "Unknown Mouse Button");
    append_input_part(text, part);
    if (text.empty() && mark_unassigned) {
        text.assign("???");
    }
}

void SettingsCommand::clear_collision(std::uint8_t code, bool& changed) {
    if (key == code) {
        key = second_key == code ? 0 : second_key;
        second_key = 0;
        changed = true;
        return;
    }
    if (second_key == code) {
        second_key = 0;
        changed = true;
    }
}
}
