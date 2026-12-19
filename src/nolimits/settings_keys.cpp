#include "nolimits/settings.hpp"

#include "engine/localization.hpp"
#include "engine/properties.hpp"
#include "engine/system.hpp"
#include "engine/text_format.hpp"
#include "engine/utf8_encoding.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

namespace nolimits {

namespace {

constexpr std::uint32_t KEY_NAME_COUNT = 0x6a;
constexpr std::uint32_t KEY_CODE_COUNT = 0x6b;
constexpr std::uint32_t BUTTON_NAME_COUNT = 3;
constexpr std::uint8_t FIRST_NUMPAD_KEY_CODE = 0x56;
constexpr std::uint32_t NUMPAD_KEY_COUNT = 0x10;

constexpr std::array<char const*, KEY_NAME_COUNT> KEY_NAMES = {
    "nl3d.sc.esc",        "nl3d.sc.f1",           "nl3d.sc.f2",          "nl3d.sc.f3",         "nl3d.sc.f4",        "nl3d.sc.f5",
    "nl3d.sc.f6",         "nl3d.sc.f7",           "nl3d.sc.f8",          "nl3d.sc.f9",         "nl3d.sc.f10",       "nl3d.sc.f11",
    "nl3d.sc.f12",        "nl3d.sc.f13",          "nl3d.sc.f14",         "nl3d.sc.f15",        "nl3d.sc.backquote", "nl3d.sc.1",
    "nl3d.sc.2",          "nl3d.sc.3",            "nl3d.sc.4",           "nl3d.sc.5",          "nl3d.sc.6",         "nl3d.sc.7",
    "nl3d.sc.8",          "nl3d.sc.9",            "nl3d.sc.0",           "nl3d.sc.minus",      "nl3d.sc.equal",     "nl3d.sc.backspace",
    "nl3d.sc.tab",        "nl3d.sc.q",            "nl3d.sc.w",           "nl3d.sc.e",          "nl3d.sc.r",         "nl3d.sc.t",
    "nl3d.sc.y",          "nl3d.sc.u",            "nl3d.sc.i",           "nl3d.sc.o",          "nl3d.sc.p",         "nl3d.sc.openbracket",
    "nl3d.sc.closebracket", "nl3d.sc.backslash",  "nl3d.sc.capslock",    "nl3d.sc.a",          "nl3d.sc.s",         "nl3d.sc.d",
    "nl3d.sc.f",          "nl3d.sc.g",            "nl3d.sc.h",           "nl3d.sc.j",          "nl3d.sc.k",         "nl3d.sc.l",
    "nl3d.sc.semicolon",  "nl3d.sc.quote",        "nl3d.sc.return",      "nl3d.sc.leftshift",  "nl3d.sc.z",         "nl3d.sc.x",
    "nl3d.sc.c",          "nl3d.sc.v",            "nl3d.sc.b",           "nl3d.sc.n",          "nl3d.sc.m",         "nl3d.sc.comma",
    "nl3d.sc.period",     "nl3d.sc.slash",        "nl3d.sc.rightshift",  "nl3d.sc.leftctrl",   "nl3d.sc.leftalt",   "nl3d.sc.space",
    "nl3d.sc.rightctrl",  "nl3d.sc.rightalt",     "nl3d.sc.pageup",      "nl3d.sc.pagedown",   "nl3d.sc.home",      "nl3d.sc.end",
    "nl3d.sc.delete",     "nl3d.sc.insert",       "nl3d.sc.up",          "nl3d.sc.down",       "nl3d.sc.left",      "nl3d.sc.right",
    "nl3d.sc.numlock",    "nl3d.sc.num0",         "nl3d.sc.num1",        "nl3d.sc.num2",       "nl3d.sc.num3",      "nl3d.sc.num4",
    "nl3d.sc.num5",       "nl3d.sc.num6",         "nl3d.sc.num7",        "nl3d.sc.num8",       "nl3d.sc.num9",      "nl3d.sc.numperiod",
    "nl3d.sc.numplus",    "nl3d.sc.numminus",     "nl3d.sc.nummul",      "nl3d.sc.numdiv",     "nl3d.sc.numequal",  "nl3d.sc.enter",
    "nl3d.sc.oem102",     "nl3d.sc.leftwin",      "nl3d.sc.rightwin",    "nl3d.sc.menu",
};

constexpr std::array<char const*, BUTTON_NAME_COUNT> BUTTON_NAMES = {"nl3d.mousebutton.left", "nl3d.mousebutton.right", "nl3d.mousebutton.middle"};

enum class ScanCodeIndex {
    escape = 1,
    f1 = 2,
    f2 = 3,
    f3 = 4,
    f4 = 5,
    f5 = 6,
    f6 = 7,
    f7 = 8,
    f8 = 9,
    f9 = 10,
    f10 = 11,
    f11 = 12,
    f12 = 13,
    f13 = 14,
    f14 = 15,
    f15 = 16,
    backspace = 30,
    tab = 31,
    return_key = 57,
    left_shift = 58,
    right_shift = 69,
    left_ctrl = 70,
    left_alt = 71,
    space = 72,
    right_ctrl = 73,
    page_up = 75,
    page_down = 76,
    home = 77,
    end = 78,
    delete_key = 79,
    insert = 80,
    up = 81,
    down = 82,
    left = 83,
    right = 84,
    numlock = 85,
    enter = 102,
    left_win = 104,
    right_win = 105,
};

char const* fixed_key_text(std::uint8_t code) {
    switch (static_cast<ScanCodeIndex>(code)) {
    case ScanCodeIndex::escape:
        return "Esc";
    case ScanCodeIndex::f1:
        return "F1";
    case ScanCodeIndex::f2:
        return "F2";
    case ScanCodeIndex::f3:
        return "F3";
    case ScanCodeIndex::f4:
        return "F4";
    case ScanCodeIndex::f5:
        return "F5";
    case ScanCodeIndex::f6:
        return "F6";
    case ScanCodeIndex::f7:
        return "F7";
    case ScanCodeIndex::f8:
        return "F8";
    case ScanCodeIndex::f9:
        return "F9";
    case ScanCodeIndex::f10:
        return "F10";
    case ScanCodeIndex::f11:
        return "F11";
    case ScanCodeIndex::f12:
        return "F12";
    case ScanCodeIndex::f13:
        return "F13";
    case ScanCodeIndex::f14:
        return "F14";
    case ScanCodeIndex::f15:
        return "F15";
    case ScanCodeIndex::backspace:
        return "Backspace";
    case ScanCodeIndex::tab:
        return "Tab";
    case ScanCodeIndex::return_key:
        return "Return";
    case ScanCodeIndex::left_shift:
        return "Shift";
    case ScanCodeIndex::right_shift:
        return "Right Shift";
    case ScanCodeIndex::left_ctrl:
        return "Ctrl";
    case ScanCodeIndex::left_alt:
        return "Option";
    case ScanCodeIndex::space:
        return "Space";
    case ScanCodeIndex::right_ctrl:
        return "Right Ctrl";
    case ScanCodeIndex::page_up:
        return "Page Up";
    case ScanCodeIndex::page_down:
        return "Page Down";
    case ScanCodeIndex::home:
        return "Home";
    case ScanCodeIndex::end:
        return "End";
    case ScanCodeIndex::delete_key:
        return "Delete";
    case ScanCodeIndex::insert:
        return "Insert";
    case ScanCodeIndex::up:
        return "Up";
    case ScanCodeIndex::down:
        return "Down";
    case ScanCodeIndex::left:
        return "Left";
    case ScanCodeIndex::right:
        return "Right";
    case ScanCodeIndex::numlock:
        return "Numlock";
    case ScanCodeIndex::enter:
        return "Enter";
    case ScanCodeIndex::left_win:
        return "Cmd";
    case ScanCodeIndex::right_win:
        return "Right Cmd";
    default:
        return nullptr;
    }
}

}

char const* key_name(std::uint8_t code) {
    auto const index = static_cast<std::uint32_t>(code) - 1;
    if (index >= KEY_NAME_COUNT) {
        return nullptr;
    }
    return KEY_NAMES[index];
}

bool key_text(std::uint8_t code, std::string& text) {
    if (code == 0) {
        text.clear();
        return false;
    }
    if (auto const* fixed = fixed_key_text(code)) {
        text.assign(fixed);
        return true;
    }
    auto const& scan_codes = engine::System::key_translation_scan_codes();
    std::size_t index = 0;
    while (scan_codes[index] != code) {
        if (++index == engine::System::translated_key_count) {
            text.clear();
            return false;
        }
    }
    auto const character = engine::System::key_layout_characters[index];
    if (character == 0) {
        engine::format_text(text, "Virtualkey%d", static_cast<std::int32_t>(index));
        return true;
    }
    engine::Utf8Encoding encoding{};
    auto const length = encoding.encode_code_point(character);
    text.clear();
    for (std::int32_t position = 0; position < length; ++position) {
        text.push_back(static_cast<char>(encoding.bytes[static_cast<std::size_t>(position)]));
    }
    if (text.empty()) {
        return false;
    }
    if (static_cast<std::uint32_t>(code) - FIRST_NUMPAD_KEY_CODE < NUMPAD_KEY_COUNT) {
        text.append(" (Numpad)");
    }
    return true;
}

bool button_text(MouseButton button, std::string& text) {
    auto const index = static_cast<std::uint32_t>(button) - 1;
    auto const* const localization = engine::localization_properties.get();
    if (index < BUTTON_NAME_COUNT && localization != nullptr) {
        if (auto const* found = localization->find_by_name(BUTTON_NAMES[index])) {
            text = *found;
            return true;
        }
    }
    text.clear();
    return false;
}

char const* button_name(MouseButton button) {
    auto const index = static_cast<std::uint32_t>(button) - 1;
    if (index >= BUTTON_NAME_COUNT) {
        return nullptr;
    }
    return BUTTON_NAMES[index];
}

std::uint8_t key_code(char const* name) {
    for (std::uint32_t code = 0; code != KEY_CODE_COUNT; ++code) {
        auto const* const candidate = key_name(static_cast<std::uint8_t>(code));
        if (candidate != nullptr && std::strcmp(candidate, name) == 0) {
            return static_cast<std::uint8_t>(code);
        }
    }
    return 0;
}

MouseButton button_code(char const* name) {
    if (std::strcmp(name, "nl3d.mousebutton.left") == 0) {
        return MouseButton::left;
    }
    if (std::strcmp(name, "nl3d.mousebutton.right") == 0) {
        return MouseButton::right;
    }
    return std::strcmp(name, "nl3d.mousebutton.middle") == 0 ? MouseButton::middle : MouseButton::none;
}

}
