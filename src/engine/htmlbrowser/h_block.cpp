#include "engine/htmlbrowser/h_block.hpp"

#include <algorithm>
#include <cstdint>

namespace engine::htmlbrowser {

HBlock::~HBlock() = default;

std::int32_t HBlock::natural_width() {
    std::int32_t widest = 0;
    for (auto const& child : children) {
        widest = std::max(widest, child->natural_width());
    }
    return widest;
}

}
