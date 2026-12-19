#include "nolimits/edit_object_pick_block.hpp"

#include "nolimits/edit_object.hpp"

#include <cstdint>

namespace nolimits {
bool EditObjectPickBlock::entry_selected(std::uint32_t render_layers, std::uint32_t entry_layers) const {
    return (entry_layers & render_layers) != 0 && !pick_disabled;
}
}
