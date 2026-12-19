#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine::lowlevelshader {

enum class RegisterType : std::uint8_t {
    repeat_count = 8,
    loop_register = 9,
    ms_fetch = 10,
};

enum class DestinationType : std::uint8_t {
    depth_output = 3,
    address = 6,
};

struct Operand;
struct ResolvedRegister;

namespace parser {
struct ParserLocation;
}

enum class Opcode : std::uint8_t {
    none = 0,
    comment = 1,
    move = 2,
    add = 3,
    subtract = 4,
    multiply = 5,
    set_greater_equal = 6,
    set_less_than = 7,
    multiply_add = 8,
    reciprocal_square_root = 9,
    reciprocal = 10,
    exponent_base_two = 11,
    logarithm_base_two = 12,
    fraction = 13,
    lighting = 14,
    absolute = 15,
    compare = 16,
    kill = 17,
    discard = 18,
    break_loop = 19,
    distance = 20,
    cross_product = 21,
    dot_product_2 = 22,
    dot_product_3 = 23,
    dot_product_4 = 24,
    minimum = 25,
    maximum = 26,
    power = 27,
    texture_projected = 28,
    texture = 29,
    texture_level = 30,
    texel_fetch_multisample = 31,
    texel_fetch = 32,
    linear_interpolation = 33,
    mix = 34,
    repeat = 35,
    end_repeat = 36,
    if_greater = 37,
    if_less = 38,
    if_greater_equal = 39,
    if_less_equal = 40,
    if_equal = 41,
    if_not_equal = 42,
    else_branch = 43,
    end_if = 44,
};
}
