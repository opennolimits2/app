#pragma once

#include "engine/lowlevelshader/low_level_shader_expression.hpp"
#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"

#include <array>
#include <cstdint>
#include <set>
#include <string>

namespace engine::lowlevelshader {
struct RegisterIndexText {
    std::string identifier;
    std::string component;
    std::int32_t offset = 0;

    RegisterIndexText* assign(parser::RegisterIndex const& index);
};
}
