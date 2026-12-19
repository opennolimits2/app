#include "engine/lowlevelshader/write_mask.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine::lowlevelshader {
namespace {
constexpr std::array LETTERS = {'x', 'y', 'z', 'w'};
}

void WriteMask::append_selected_components(std::string& code) const {
    if (static_cast<std::uint32_t>(component_count) > 3) {
        return;
    }
    code.push_back('.');
    for (std::size_t component = 0; component < LETTERS.size(); ++component) {
        if (components[component] != 0) {
            code.push_back(LETTERS[component]);
        }
    }
}

}
