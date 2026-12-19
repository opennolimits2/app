#pragma once

#include <string>
#include <vector>

namespace engine::lowlevelshader {
bool contains_name(std::vector<std::string> const* names, char const* const* text);
}
