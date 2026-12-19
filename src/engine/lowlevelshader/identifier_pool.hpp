#pragma once

#include "engine/lowlevelshader/low_level_shader_expression.hpp"

#include <array>
#include <set>
#include <string>

namespace engine::lowlevelshader {
struct IdentifierPool {
    std::set<std::string, std::less<>> identifiers;

    char const* intern(char const* text);
};
}
