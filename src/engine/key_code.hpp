#pragma once

#include "engine/flags.hpp"

#include <cstdint>

namespace engine {

enum class KeyCode : std::uint8_t {
    none = 0x00,
    escape = 0x01,
    enter = 0x02,
    return_key = 0x03,
    tab = 0x04,
    backspace = 0x05,
    home = 0x06,
    end = 0x07,
    space = 0x20,
    a = 0x61,
    c = 0x63,
    q = 0x71,
    v = 0x76,
    x = 0x78,
    delete_key = 0x7f,
    control = 0x80,
    alt = 0x81,
    shift = 0x82,
    up = 0x83,
    down = 0x84,
    left = 0x85,
    right = 0x86,
    page_up = 0x87,
    page_down = 0x88,
    f1 = 0x89,
    f2 = 0x8a,
    f3 = 0x8b,
    f4 = 0x8c,
    f5 = 0x8d,
    f6 = 0x8e,
    f7 = 0x8f,
    f8 = 0x90,
    f9 = 0x91,
    f10 = 0x92,
    f11 = 0x93,
    f12 = 0x94,
    f13 = 0x95,
    keypad_0 = 0x98,
    keypad_1 = 0x99,
    keypad_2 = 0x9a,
    keypad_3 = 0x9b,
    keypad_4 = 0x9c,
    keypad_5 = 0x9d,
    keypad_6 = 0x9e,
    keypad_7 = 0x9f,
    keypad_8 = 0xa0,
    keypad_9 = 0xa1,
    keypad_period = 0xa2,
    keypad_plus = 0xa3,
    keypad_minus = 0xa4,
    keypad_multiply = 0xa5,
    keypad_divide = 0xa6,
    caps_lock = 0xa7,
    num_lock = 0xa8,
    insert = 0xa9,
    keypad_equal = 0xaa,
    left_windows = 0xab,
    right_windows = 0xac,
    menu = 0xad,
    command = 0xae,
};

enum class KeyAction : std::int32_t {
    released = 0,
    pressed = 1,
    repeated = 2,
};

enum class KeyModifier : std::uint8_t {
    shift = 0x1,
    alt = 0x2,
    command = 0x4,
};
}

template <>
inline constexpr bool is_flag_enum<engine::KeyModifier> = true;
