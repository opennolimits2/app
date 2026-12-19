#pragma once

#include "engine/flags.hpp"

#include <cstdint>
#include <map>
#include <string>

namespace engine {

enum class TextTemplateMode : std::int32_t {
    normal = 0,
    locked = 1,
};
}

template <>
inline constexpr bool is_flag_enum<engine::TextTemplateMode> = true;

namespace engine {

struct TextTemplateValue {
    std::string text;
    TextTemplateMode mode = TextTemplateMode::normal;
};

struct TextTemplate {
    std::map<std::string, TextTemplateValue> values;

    void set(char const* key, char const* text, TextTemplateMode mode);
    void render(std::string& text) const;
};

}
