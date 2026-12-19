#include "engine/sdl/sdl_native.hpp"

#include "engine/linear_algebra.hpp"
#include "engine/occlusion_culling.hpp"
#include "engine/system.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <locale>
#include <memory>
#include <string>
#include <vector>

namespace engine::sdl {

namespace {

constexpr std::array<SDL_Scancode, 128> mac_key_scancodes = {
    SDL_SCANCODE_A,           SDL_SCANCODE_S,            SDL_SCANCODE_D,           SDL_SCANCODE_F,           SDL_SCANCODE_H,
    SDL_SCANCODE_G,           SDL_SCANCODE_Z,            SDL_SCANCODE_X,           SDL_SCANCODE_C,           SDL_SCANCODE_V,
    SDL_SCANCODE_NONUSBACKSLASH, SDL_SCANCODE_B,         SDL_SCANCODE_Q,           SDL_SCANCODE_W,           SDL_SCANCODE_E,
    SDL_SCANCODE_R,           SDL_SCANCODE_Y,            SDL_SCANCODE_T,           SDL_SCANCODE_1,           SDL_SCANCODE_2,
    SDL_SCANCODE_3,           SDL_SCANCODE_4,            SDL_SCANCODE_6,           SDL_SCANCODE_5,           SDL_SCANCODE_EQUALS,
    SDL_SCANCODE_9,           SDL_SCANCODE_7,            SDL_SCANCODE_MINUS,       SDL_SCANCODE_8,           SDL_SCANCODE_0,
    SDL_SCANCODE_RIGHTBRACKET, SDL_SCANCODE_O,           SDL_SCANCODE_U,           SDL_SCANCODE_LEFTBRACKET, SDL_SCANCODE_I,
    SDL_SCANCODE_P,           SDL_SCANCODE_RETURN,       SDL_SCANCODE_L,           SDL_SCANCODE_J,           SDL_SCANCODE_APOSTROPHE,
    SDL_SCANCODE_K,           SDL_SCANCODE_SEMICOLON,    SDL_SCANCODE_BACKSLASH,   SDL_SCANCODE_COMMA,       SDL_SCANCODE_SLASH,
    SDL_SCANCODE_N,           SDL_SCANCODE_M,            SDL_SCANCODE_PERIOD,      SDL_SCANCODE_TAB,         SDL_SCANCODE_SPACE,
    SDL_SCANCODE_GRAVE,       SDL_SCANCODE_BACKSPACE,    SDL_SCANCODE_UNKNOWN,     SDL_SCANCODE_ESCAPE,      SDL_SCANCODE_RGUI,
    SDL_SCANCODE_LGUI,        SDL_SCANCODE_LSHIFT,       SDL_SCANCODE_CAPSLOCK,    SDL_SCANCODE_LALT,        SDL_SCANCODE_LCTRL,
    SDL_SCANCODE_RSHIFT,      SDL_SCANCODE_RALT,         SDL_SCANCODE_RCTRL,       SDL_SCANCODE_UNKNOWN,     SDL_SCANCODE_F17,
    SDL_SCANCODE_KP_PERIOD,   SDL_SCANCODE_UNKNOWN,      SDL_SCANCODE_KP_MULTIPLY, SDL_SCANCODE_UNKNOWN,     SDL_SCANCODE_KP_PLUS,
    SDL_SCANCODE_UNKNOWN,     SDL_SCANCODE_NUMLOCKCLEAR, SDL_SCANCODE_VOLUMEUP,    SDL_SCANCODE_VOLUMEDOWN,  SDL_SCANCODE_MUTE,
    SDL_SCANCODE_KP_DIVIDE,   SDL_SCANCODE_KP_ENTER,     SDL_SCANCODE_UNKNOWN,     SDL_SCANCODE_KP_MINUS,    SDL_SCANCODE_F18,
    SDL_SCANCODE_F19,         SDL_SCANCODE_KP_EQUALS,    SDL_SCANCODE_KP_0,        SDL_SCANCODE_KP_1,        SDL_SCANCODE_KP_2,
    SDL_SCANCODE_KP_3,        SDL_SCANCODE_KP_4,         SDL_SCANCODE_KP_5,        SDL_SCANCODE_KP_6,        SDL_SCANCODE_KP_7,
    SDL_SCANCODE_F20,         SDL_SCANCODE_KP_8,         SDL_SCANCODE_KP_9,        SDL_SCANCODE_INTERNATIONAL3, SDL_SCANCODE_INTERNATIONAL1,
    SDL_SCANCODE_KP_COMMA,    SDL_SCANCODE_F5,           SDL_SCANCODE_F6,          SDL_SCANCODE_F7,          SDL_SCANCODE_F3,
    SDL_SCANCODE_F8,          SDL_SCANCODE_F9,           SDL_SCANCODE_UNKNOWN,     SDL_SCANCODE_F11,         SDL_SCANCODE_UNKNOWN,
    SDL_SCANCODE_F13,         SDL_SCANCODE_F16,          SDL_SCANCODE_F14,         SDL_SCANCODE_UNKNOWN,     SDL_SCANCODE_F10,
    SDL_SCANCODE_APPLICATION, SDL_SCANCODE_F12,          SDL_SCANCODE_UNKNOWN,     SDL_SCANCODE_F15,         SDL_SCANCODE_HELP,
    SDL_SCANCODE_HOME,        SDL_SCANCODE_PAGEUP,       SDL_SCANCODE_DELETE,      SDL_SCANCODE_F4,          SDL_SCANCODE_END,
    SDL_SCANCODE_F2,          SDL_SCANCODE_PAGEDOWN,     SDL_SCANCODE_F1,          SDL_SCANCODE_LEFT,        SDL_SCANCODE_RIGHT,
    SDL_SCANCODE_DOWN,        SDL_SCANCODE_UP,           SDL_SCANCODE_POWER,
};

constexpr std::uint16_t NO_MAC_KEY_CODE = 0xffff;
constexpr std::uint32_t first_printable_character = 0x20;
constexpr std::uint32_t printable_character_count = 0x60;

constexpr std::array<std::uint8_t, System::translated_key_count> default_keys = {
    0x61, 0x73, 0x64, 0x66, 0x68, 0x67, 0x7a, 0x78, 0x63, 0x76, 0x5e, 0x62, 0x71, 0x77, 0x65, 0x72,
    0x79, 0x74, 0x31, 0x32, 0x33, 0x34, 0x36, 0x35, 0x3d, 0x39, 0x37, 0x2d, 0x38, 0x30, 0x5d, 0x6f,
    0x75, 0x5b, 0x69, 0x70, 0x03, 0x6c, 0x6a, 0x27, 0x6b, 0x3b, 0x5c, 0x2c, 0x2f, 0x6e, 0x6d, 0x2e,
    0x04, 0x20, 0x60, 0x05, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xa8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x8d, 0x8e, 0x8f, 0x8b, 0x90, 0x91, 0x00, 0x93, 0x00, 0x95, 0x00, 0x00, 0x00, 0x92, 0x00, 0x94,
    0x00, 0x00, 0xa9, 0x06, 0x87, 0x7f, 0x8c, 0x07, 0x8a, 0x88, 0x89, 0x85, 0x86, 0x84, 0x83,
};

constexpr std::array<std::uint8_t, System::translated_key_count> default_scan_codes = {
    0x2e, 0x2f, 0x30, 0x31, 0x33, 0x32, 0x3b, 0x3c, 0x3d, 0x3e, 0x11, 0x3f, 0x20, 0x21, 0x22, 0x23,
    0x25, 0x24, 0x12, 0x13, 0x14, 0x15, 0x17, 0x16, 0x1d, 0x1a, 0x18, 0x1c, 0x19, 0x1b, 0x2b, 0x28,
    0x26, 0x2a, 0x27, 0x29, 0x39, 0x36, 0x34, 0x38, 0x35, 0x37, 0x2c, 0x42, 0x44, 0x40, 0x41, 0x43,
    0x1f, 0x48, 0x67, 0x1e, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x60, 0x00, 0x63, 0x00, 0x61, 0x00, 0x55, 0x00, 0x00, 0x00, 0x64, 0x66, 0x00, 0x62, 0x00,
    0x00, 0x65, 0x56, 0x57, 0x58, 0x59, 0x5a, 0x5b, 0x5c, 0x5d, 0x00, 0x5e, 0x5f, 0x00, 0x00, 0x00,
    0x06, 0x07, 0x08, 0x04, 0x09, 0x0a, 0x00, 0x0c, 0x00, 0x0e, 0x00, 0x00, 0x00, 0x0b, 0x00, 0x0d,
    0x00, 0x00, 0x50, 0x4d, 0x4b, 0x4f, 0x05, 0x4e, 0x03, 0x4c, 0x02, 0x53, 0x54, 0x52, 0x51,
};

struct KeypadKey {
    std::uint8_t key_code = 0;
    std::uint8_t key = 0;
};

constexpr std::array keypad_keys = {
    KeypadKey{.key_code = 0x59, .key = 0x9f}, KeypadKey{.key_code = 0x5b, .key = 0xa0}, KeypadKey{.key_code = 0x5c, .key = 0xa1},
    KeypadKey{.key_code = 0x41, .key = 0xa2}, KeypadKey{.key_code = 0x45, .key = 0xa3}, KeypadKey{.key_code = 0x4e, .key = 0xa4},
    KeypadKey{.key_code = 0x43, .key = 0xa5}, KeypadKey{.key_code = 0x4b, .key = 0xa6}, KeypadKey{.key_code = 0x4c, .key = 0x02},
    KeypadKey{.key_code = 0x51, .key = 0xaa}, KeypadKey{.key_code = 0x52, .key = 0x98}, KeypadKey{.key_code = 0x53, .key = 0x99},
    KeypadKey{.key_code = 0x54, .key = 0x9a}, KeypadKey{.key_code = 0x55, .key = 0x9b}, KeypadKey{.key_code = 0x56, .key = 0x9c},
    KeypadKey{.key_code = 0x57, .key = 0x9d}, KeypadKey{.key_code = 0x58, .key = 0x9e},
};

struct ScancodeAlias {
    SDL_Scancode scancode;
    std::uint16_t key_code;
};

constexpr std::array SCANCODE_ALIASES = {
    ScancodeAlias{SDL_SCANCODE_INSERT, 0x72},
    ScancodeAlias{SDL_SCANCODE_PRINTSCREEN, 0x69},
    ScancodeAlias{SDL_SCANCODE_NONUSHASH, 0x2a},
};

std::string& comma_locale_storage() {
    static std::string name;
    return name;
}

}

std::string const& comma_numeric_locale_name() {
    return comma_locale_storage();
}

std::uint16_t mac_key_code(SDL_Scancode scancode) {
    static auto const reverse = [] {
        std::array<std::uint16_t, SDL_SCANCODE_COUNT> table;
        table.fill(NO_MAC_KEY_CODE);
        for (std::size_t key_code = 0; key_code < mac_key_scancodes.size(); ++key_code) {
            auto const mapped = mac_key_scancodes[key_code];
            if (mapped != SDL_SCANCODE_UNKNOWN) {
                table[static_cast<std::size_t>(mapped)] = static_cast<std::uint16_t>(key_code);
            }
        }
        for (auto const& alias : SCANCODE_ALIASES) {
            table[static_cast<std::size_t>(alias.scancode)] = alias.key_code;
        }
        return table;
    }();
    if (scancode < 0 || scancode >= SDL_SCANCODE_COUNT) {
        return NO_MAC_KEY_CODE;
    }
    return reverse[static_cast<std::size_t>(scancode)];
}

bool is_mapped_mac_key_code(std::uint16_t key_code) {
    return key_code != NO_MAC_KEY_CODE;
}

}

namespace engine {

std::uint32_t System::translate_key_code(std::uint16_t key_code) {
    if (key_code >= sdl::mac_key_scancodes.size()) {
        return 0;
    }
    auto const scancode = sdl::mac_key_scancodes[key_code];
    if (scancode == SDL_SCANCODE_UNKNOWN) {
        return 0;
    }
    auto const key = SDL_GetKeyFromScancode(scancode, SDL_KMOD_NONE, false);
    if (key == SDLK_UNKNOWN || (key & SDLK_SCANCODE_MASK) != 0) {
        return 0;
    }
    return static_cast<std::uint32_t>(key);
}

void System::initialize_key_translation() {
    auto& keys = key_translation_keys();
    std::copy(sdl::default_keys.begin(), sdl::default_keys.end(), keys.begin());
    std::copy(sdl::default_scan_codes.begin(), sdl::default_scan_codes.end(), key_translation_scan_codes().begin());
    auto& characters = key_layout_characters;
    for (std::size_t key_code = 0; key_code < translated_key_count; ++key_code) {
        characters[key_code] = translate_key_code(static_cast<std::uint16_t>(key_code));
    }
    for (std::size_t key_code = 0; key_code < translated_key_count; ++key_code) {
        auto const character = characters[key_code];
        if (character - sdl::first_printable_character < sdl::printable_character_count) {
            keys[key_code] = static_cast<std::uint8_t>(character);
        }
    }
    for (auto const& keypad_key : sdl::keypad_keys) {
        keys[keypad_key.key_code] = keypad_key.key;
    }
}

bool System::initialize_platform(std::vector<std::string> const&) {
    initialize_key_translation();
    decimal_separator_style() = DecimalSeparatorStyle::undetected;
    sdl::comma_locale_storage().clear();
    std::vector<std::string> locale_names;
    std::unique_ptr<SDL_Locale*, decltype(&SDL_free)> const preferred(SDL_GetPreferredLocales(nullptr), &SDL_free);
    if (preferred != nullptr) {
        for (auto const* entry = preferred.get(); *entry != nullptr; ++entry) {
            auto const* const locale = *entry;
            std::string const language = locale->language;
            if (locale->country != nullptr) {
                auto const region = language + "_" + locale->country;
                locale_names.push_back(region + ".UTF-8");
                locale_names.push_back(region);
            }
            locale_names.push_back(language + ".UTF-8");
            locale_names.push_back(language);
        }
    }
    locale_names.emplace_back("");
    for (auto const& name : locale_names) {
        try {
            auto const separator = std::use_facet<std::numpunct<char>>(std::locale(name)).decimal_point();
            if (separator == ',') {
                decimal_separator_style() = DecimalSeparatorStyle::comma;
                sdl::comma_locale_storage() = name;
            } else if (separator == '.') {
                decimal_separator_style() = DecimalSeparatorStyle::point;
            }
            break;
        } catch (std::exception const&) {
        }
    }
    logical_processor_count() = static_cast<std::uint32_t>(std::max(SDL_GetNumLogicalCPUCores(), 1));
    auto const counts = sdl::probe_processor_counts();
    physical_processor_count() = counts.physical;
    processor_package_count() = counts.packages;
    auto const line = SDL_GetCPUCacheLineSize();
    if (line >= 2) {
        cache_line_size() = static_cast<std::uint32_t>(line);
    }
    auto& version = system_version();
    auto const reported = sdl::probe_system_version();
    version.major = reported.major;
    version.minor = reported.minor;
    version.patch = reported.patch;
    multiply_matrix4x4_implementation = &multiply_matrix4x4;
    concatenate_matrix4x4_implementation = &multiply_matrix4x4;
    transform_point_matrix4x4_implementation = &transform_point_matrix4x4;
    rotate_vector_matrix4x4_implementation = &rotate_vector_matrix4x4;
    multiply_affine_matrix4x4_implementation = &multiply_affine_matrix4x4;
    cross_implementation = &cross;
    transform_positions_implementation = &transform_positions;
    depth_fill_implementation = &fill_depth;
    span_test_implementation = &test_spans;
    auto scale = 1.0f;
    if (backing_scale_enabled() != 0) {
        scale = sdl::desktop_pixel_scale();
    }
    stored_backing_scale_factor() = scale;
    display_scale_factor() = sdl::desktop_display_scale();
    return true;
}

}
