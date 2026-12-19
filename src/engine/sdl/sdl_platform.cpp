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
#include <utility>
#include <vector>

namespace engine::sdl {

namespace {

struct KeyTranslation {
    SDL_Scancode scancode = SDL_SCANCODE_UNKNOWN;
    std::uint8_t scan_code = 0;
    KeyCode default_key = KeyCode::none;
    System::TranslatedKey translated{};
};

std::array key_translations = {
    KeyTranslation{.scancode = SDL_SCANCODE_A, .scan_code = 0x2e, .default_key = KeyCode{'a'}},
    KeyTranslation{.scancode = SDL_SCANCODE_B, .scan_code = 0x3f, .default_key = KeyCode{'b'}},
    KeyTranslation{.scancode = SDL_SCANCODE_C, .scan_code = 0x3d, .default_key = KeyCode{'c'}},
    KeyTranslation{.scancode = SDL_SCANCODE_D, .scan_code = 0x30, .default_key = KeyCode{'d'}},
    KeyTranslation{.scancode = SDL_SCANCODE_E, .scan_code = 0x22, .default_key = KeyCode{'e'}},
    KeyTranslation{.scancode = SDL_SCANCODE_F, .scan_code = 0x31, .default_key = KeyCode{'f'}},
    KeyTranslation{.scancode = SDL_SCANCODE_G, .scan_code = 0x32, .default_key = KeyCode{'g'}},
    KeyTranslation{.scancode = SDL_SCANCODE_H, .scan_code = 0x33, .default_key = KeyCode{'h'}},
    KeyTranslation{.scancode = SDL_SCANCODE_I, .scan_code = 0x27, .default_key = KeyCode{'i'}},
    KeyTranslation{.scancode = SDL_SCANCODE_J, .scan_code = 0x34, .default_key = KeyCode{'j'}},
    KeyTranslation{.scancode = SDL_SCANCODE_K, .scan_code = 0x35, .default_key = KeyCode{'k'}},
    KeyTranslation{.scancode = SDL_SCANCODE_L, .scan_code = 0x36, .default_key = KeyCode{'l'}},
    KeyTranslation{.scancode = SDL_SCANCODE_M, .scan_code = 0x41, .default_key = KeyCode{'m'}},
    KeyTranslation{.scancode = SDL_SCANCODE_N, .scan_code = 0x40, .default_key = KeyCode{'n'}},
    KeyTranslation{.scancode = SDL_SCANCODE_O, .scan_code = 0x28, .default_key = KeyCode{'o'}},
    KeyTranslation{.scancode = SDL_SCANCODE_P, .scan_code = 0x29, .default_key = KeyCode{'p'}},
    KeyTranslation{.scancode = SDL_SCANCODE_Q, .scan_code = 0x20, .default_key = KeyCode{'q'}},
    KeyTranslation{.scancode = SDL_SCANCODE_R, .scan_code = 0x23, .default_key = KeyCode{'r'}},
    KeyTranslation{.scancode = SDL_SCANCODE_S, .scan_code = 0x2f, .default_key = KeyCode{'s'}},
    KeyTranslation{.scancode = SDL_SCANCODE_T, .scan_code = 0x24, .default_key = KeyCode{'t'}},
    KeyTranslation{.scancode = SDL_SCANCODE_U, .scan_code = 0x26, .default_key = KeyCode{'u'}},
    KeyTranslation{.scancode = SDL_SCANCODE_V, .scan_code = 0x3e, .default_key = KeyCode{'v'}},
    KeyTranslation{.scancode = SDL_SCANCODE_W, .scan_code = 0x21, .default_key = KeyCode{'w'}},
    KeyTranslation{.scancode = SDL_SCANCODE_X, .scan_code = 0x3c, .default_key = KeyCode{'x'}},
    KeyTranslation{.scancode = SDL_SCANCODE_Y, .scan_code = 0x25, .default_key = KeyCode{'y'}},
    KeyTranslation{.scancode = SDL_SCANCODE_Z, .scan_code = 0x3b, .default_key = KeyCode{'z'}},
    KeyTranslation{.scancode = SDL_SCANCODE_1, .scan_code = 0x12, .default_key = KeyCode{'1'}},
    KeyTranslation{.scancode = SDL_SCANCODE_2, .scan_code = 0x13, .default_key = KeyCode{'2'}},
    KeyTranslation{.scancode = SDL_SCANCODE_3, .scan_code = 0x14, .default_key = KeyCode{'3'}},
    KeyTranslation{.scancode = SDL_SCANCODE_4, .scan_code = 0x15, .default_key = KeyCode{'4'}},
    KeyTranslation{.scancode = SDL_SCANCODE_5, .scan_code = 0x16, .default_key = KeyCode{'5'}},
    KeyTranslation{.scancode = SDL_SCANCODE_6, .scan_code = 0x17, .default_key = KeyCode{'6'}},
    KeyTranslation{.scancode = SDL_SCANCODE_7, .scan_code = 0x18, .default_key = KeyCode{'7'}},
    KeyTranslation{.scancode = SDL_SCANCODE_8, .scan_code = 0x19, .default_key = KeyCode{'8'}},
    KeyTranslation{.scancode = SDL_SCANCODE_9, .scan_code = 0x1a, .default_key = KeyCode{'9'}},
    KeyTranslation{.scancode = SDL_SCANCODE_0, .scan_code = 0x1b, .default_key = KeyCode{'0'}},
    KeyTranslation{.scancode = SDL_SCANCODE_RETURN, .scan_code = 0x39, .default_key = KeyCode::return_key},
    KeyTranslation{.scancode = SDL_SCANCODE_ESCAPE, .scan_code = 0x01, .default_key = KeyCode::escape},
    KeyTranslation{.scancode = SDL_SCANCODE_BACKSPACE, .scan_code = 0x1e, .default_key = KeyCode::backspace},
    KeyTranslation{.scancode = SDL_SCANCODE_TAB, .scan_code = 0x1f, .default_key = KeyCode::tab},
    KeyTranslation{.scancode = SDL_SCANCODE_SPACE, .scan_code = 0x48, .default_key = KeyCode::space},
    KeyTranslation{.scancode = SDL_SCANCODE_MINUS, .scan_code = 0x1c, .default_key = KeyCode{'-'}},
    KeyTranslation{.scancode = SDL_SCANCODE_EQUALS, .scan_code = 0x1d, .default_key = KeyCode{'='}},
    KeyTranslation{.scancode = SDL_SCANCODE_LEFTBRACKET, .scan_code = 0x2a, .default_key = KeyCode{'['}},
    KeyTranslation{.scancode = SDL_SCANCODE_RIGHTBRACKET, .scan_code = 0x2b, .default_key = KeyCode{']'}},
    KeyTranslation{.scancode = SDL_SCANCODE_BACKSLASH, .scan_code = 0x2c, .default_key = KeyCode{'\\'}},
    KeyTranslation{.scancode = SDL_SCANCODE_SEMICOLON, .scan_code = 0x37, .default_key = KeyCode{';'}},
    KeyTranslation{.scancode = SDL_SCANCODE_APOSTROPHE, .scan_code = 0x38, .default_key = KeyCode{'\''}},
    KeyTranslation{.scancode = SDL_SCANCODE_GRAVE, .scan_code = 0x67, .default_key = KeyCode{'`'}},
    KeyTranslation{.scancode = SDL_SCANCODE_COMMA, .scan_code = 0x42, .default_key = KeyCode{','}},
    KeyTranslation{.scancode = SDL_SCANCODE_PERIOD, .scan_code = 0x43, .default_key = KeyCode{'.'}},
    KeyTranslation{.scancode = SDL_SCANCODE_SLASH, .scan_code = 0x44, .default_key = KeyCode{'/'}},
    KeyTranslation{.scancode = SDL_SCANCODE_F1, .scan_code = 0x02, .default_key = KeyCode::f1},
    KeyTranslation{.scancode = SDL_SCANCODE_F2, .scan_code = 0x03, .default_key = KeyCode::f2},
    KeyTranslation{.scancode = SDL_SCANCODE_F3, .scan_code = 0x04, .default_key = KeyCode::f3},
    KeyTranslation{.scancode = SDL_SCANCODE_F4, .scan_code = 0x05, .default_key = KeyCode::f4},
    KeyTranslation{.scancode = SDL_SCANCODE_F5, .scan_code = 0x06, .default_key = KeyCode::f5},
    KeyTranslation{.scancode = SDL_SCANCODE_F6, .scan_code = 0x07, .default_key = KeyCode::f6},
    KeyTranslation{.scancode = SDL_SCANCODE_F7, .scan_code = 0x08, .default_key = KeyCode::f7},
    KeyTranslation{.scancode = SDL_SCANCODE_F8, .scan_code = 0x09, .default_key = KeyCode::f8},
    KeyTranslation{.scancode = SDL_SCANCODE_F9, .scan_code = 0x0a, .default_key = KeyCode::f9},
    KeyTranslation{.scancode = SDL_SCANCODE_F10, .scan_code = 0x0b, .default_key = KeyCode::f10},
    KeyTranslation{.scancode = SDL_SCANCODE_F11, .scan_code = 0x0c, .default_key = KeyCode::f11},
    KeyTranslation{.scancode = SDL_SCANCODE_F12, .scan_code = 0x0d, .default_key = KeyCode::f12},
    KeyTranslation{.scancode = SDL_SCANCODE_INSERT, .scan_code = 0x50, .default_key = KeyCode::insert},
    KeyTranslation{.scancode = SDL_SCANCODE_HOME, .scan_code = 0x4d, .default_key = KeyCode::home},
    KeyTranslation{.scancode = SDL_SCANCODE_PAGEUP, .scan_code = 0x4b, .default_key = KeyCode::page_up},
    KeyTranslation{.scancode = SDL_SCANCODE_DELETE, .scan_code = 0x4f, .default_key = KeyCode::delete_key},
    KeyTranslation{.scancode = SDL_SCANCODE_END, .scan_code = 0x4e, .default_key = KeyCode::end},
    KeyTranslation{.scancode = SDL_SCANCODE_PAGEDOWN, .scan_code = 0x4c, .default_key = KeyCode::page_down},
    KeyTranslation{.scancode = SDL_SCANCODE_RIGHT, .scan_code = 0x54, .default_key = KeyCode::right},
    KeyTranslation{.scancode = SDL_SCANCODE_LEFT, .scan_code = 0x53, .default_key = KeyCode::left},
    KeyTranslation{.scancode = SDL_SCANCODE_DOWN, .scan_code = 0x52, .default_key = KeyCode::down},
    KeyTranslation{.scancode = SDL_SCANCODE_UP, .scan_code = 0x51, .default_key = KeyCode::up},
    KeyTranslation{.scancode = SDL_SCANCODE_NUMLOCKCLEAR, .scan_code = 0x55, .default_key = KeyCode::num_lock},
    KeyTranslation{.scancode = SDL_SCANCODE_KP_DIVIDE, .scan_code = 0x64, .default_key = KeyCode::keypad_divide},
    KeyTranslation{.scancode = SDL_SCANCODE_KP_MULTIPLY, .scan_code = 0x63, .default_key = KeyCode::keypad_multiply},
    KeyTranslation{.scancode = SDL_SCANCODE_KP_MINUS, .scan_code = 0x62, .default_key = KeyCode::keypad_minus},
    KeyTranslation{.scancode = SDL_SCANCODE_KP_PLUS, .scan_code = 0x61, .default_key = KeyCode::keypad_plus},
    KeyTranslation{.scancode = SDL_SCANCODE_KP_ENTER, .scan_code = 0x66, .default_key = KeyCode::enter},
    KeyTranslation{.scancode = SDL_SCANCODE_KP_1, .scan_code = 0x57, .default_key = KeyCode::keypad_1},
    KeyTranslation{.scancode = SDL_SCANCODE_KP_2, .scan_code = 0x58, .default_key = KeyCode::keypad_2},
    KeyTranslation{.scancode = SDL_SCANCODE_KP_3, .scan_code = 0x59, .default_key = KeyCode::keypad_3},
    KeyTranslation{.scancode = SDL_SCANCODE_KP_4, .scan_code = 0x5a, .default_key = KeyCode::keypad_4},
    KeyTranslation{.scancode = SDL_SCANCODE_KP_5, .scan_code = 0x5b, .default_key = KeyCode::keypad_5},
    KeyTranslation{.scancode = SDL_SCANCODE_KP_6, .scan_code = 0x5c, .default_key = KeyCode::keypad_6},
    KeyTranslation{.scancode = SDL_SCANCODE_KP_7, .scan_code = 0x5d, .default_key = KeyCode::keypad_7},
    KeyTranslation{.scancode = SDL_SCANCODE_KP_8, .scan_code = 0x5e, .default_key = KeyCode::keypad_8},
    KeyTranslation{.scancode = SDL_SCANCODE_KP_9, .scan_code = 0x5f, .default_key = KeyCode::keypad_9},
    KeyTranslation{.scancode = SDL_SCANCODE_KP_0, .scan_code = 0x56, .default_key = KeyCode::keypad_0},
    KeyTranslation{.scancode = SDL_SCANCODE_KP_PERIOD, .scan_code = 0x60, .default_key = KeyCode::keypad_period},
    KeyTranslation{.scancode = SDL_SCANCODE_NONUSBACKSLASH, .scan_code = 0x11, .default_key = KeyCode{'^'}},
    KeyTranslation{.scancode = SDL_SCANCODE_KP_EQUALS, .scan_code = 0x65, .default_key = KeyCode::keypad_equal},
    KeyTranslation{.scancode = SDL_SCANCODE_F13, .scan_code = 0x0e, .default_key = KeyCode::f13},
    KeyTranslation{.scancode = SDL_SCANCODE_F14},
    KeyTranslation{.scancode = SDL_SCANCODE_F15},
    KeyTranslation{.scancode = SDL_SCANCODE_F16},
    KeyTranslation{.scancode = SDL_SCANCODE_F17},
    KeyTranslation{.scancode = SDL_SCANCODE_F18},
    KeyTranslation{.scancode = SDL_SCANCODE_F19},
    KeyTranslation{.scancode = SDL_SCANCODE_F20},
    KeyTranslation{.scancode = SDL_SCANCODE_APPLICATION},
    KeyTranslation{.scancode = SDL_SCANCODE_MUTE},
    KeyTranslation{.scancode = SDL_SCANCODE_VOLUMEUP},
    KeyTranslation{.scancode = SDL_SCANCODE_VOLUMEDOWN},
    KeyTranslation{.scancode = SDL_SCANCODE_KP_COMMA},
    KeyTranslation{.scancode = SDL_SCANCODE_INTERNATIONAL1},
    KeyTranslation{.scancode = SDL_SCANCODE_INTERNATIONAL3},
};

constexpr std::uint32_t first_printable_character = 0x20;
constexpr std::uint32_t printable_character_count = 0x60;

struct ScancodeAlias {
    SDL_Scancode scancode = SDL_SCANCODE_UNKNOWN;
    SDL_Scancode translated_as = SDL_SCANCODE_UNKNOWN;
};

constexpr std::array SCANCODE_ALIASES = {
    ScancodeAlias{.scancode = SDL_SCANCODE_HELP, .translated_as = SDL_SCANCODE_INSERT},
    ScancodeAlias{.scancode = SDL_SCANCODE_PRINTSCREEN, .translated_as = SDL_SCANCODE_F13},
    ScancodeAlias{.scancode = SDL_SCANCODE_NONUSHASH, .translated_as = SDL_SCANCODE_BACKSLASH},
};

struct CharacterAlias {
    SDL_Keycode character = SDLK_UNKNOWN;
    SDL_Scancode translated_as = SDL_SCANCODE_UNKNOWN;
};

constexpr std::array CHARACTER_ALIASES = {
    CharacterAlias{.character = SDLK_PLUS, .translated_as = SDL_SCANCODE_KP_PLUS},
    CharacterAlias{.character = SDLK_EQUALS, .translated_as = SDL_SCANCODE_KP_PLUS},
    CharacterAlias{.character = SDLK_MINUS, .translated_as = SDL_SCANCODE_KP_MINUS},
};

std::string& comma_locale_storage() {
    static std::string name;
    return name;
}

}

std::string const& comma_numeric_locale_name() {
    return comma_locale_storage();
}

SDLKeyTranslation SDLKeyTranslation::translate(SDL_Scancode scancode, SDL_Keycode character) {
    auto const alias = std::ranges::find(SCANCODE_ALIASES, scancode, &ScancodeAlias::scancode);
    auto const translated_as = alias == SCANCODE_ALIASES.end() ? scancode : alias->translated_as;
    auto translation = std::ranges::find(key_translations, translated_as, &KeyTranslation::scancode);
    if (translation == key_translations.end()) {
        return {};
    }
    auto const character_alias = std::ranges::find(CHARACTER_ALIASES, character, &CharacterAlias::character);
    if (character_alias != CHARACTER_ALIASES.end() && translation->default_key < KeyCode::control) {
        translation = std::ranges::find(key_translations, character_alias->translated_as, &KeyTranslation::scancode);
    }
    return {.key = translation->translated.key, .scan_code = translation->scan_code};
}

}

namespace engine {

System::TranslatedKey const& System::translated_key(std::int32_t scan_code) {
    static TranslatedKey const untranslated;
    auto const translation = std::ranges::find(sdl::key_translations, scan_code, &sdl::KeyTranslation::scan_code);
    if (scan_code == 0 || translation == sdl::key_translations.end()) {
        return untranslated;
    }
    return translation->translated;
}

void System::initialize_key_translation() {
    for (auto& translation : sdl::key_translations) {
        auto const layout_key = SDL_GetKeyFromScancode(translation.scancode, SDL_KMOD_NONE, false);
        auto const character = (layout_key & SDLK_SCANCODE_MASK) != 0 ? 0 : static_cast<std::uint32_t>(layout_key);
        auto const printable = character - sdl::first_printable_character < sdl::printable_character_count;
        auto const follows_layout = printable && translation.default_key < KeyCode::control;
        std::string name = SDL_GetKeyName(layout_key);
        if (name.empty()) {
            name = SDL_GetScancodeName(translation.scancode);
        }
        translation.translated = {
            .key = follows_layout ? static_cast<KeyCode>(character) : translation.default_key,
            .layout_character = character,
            .name = std::move(name),
        };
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
