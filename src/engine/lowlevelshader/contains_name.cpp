#include "engine/lowlevelshader/contains_name.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace engine::lowlevelshader {

bool contains_name(std::vector<std::string> const* names, char const* const* text) {
    return std::find(names->begin(), names->end(), *text) != names->end();
}
}
