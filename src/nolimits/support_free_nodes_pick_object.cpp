#include "nolimits/support_free_nodes_pick_object.hpp"

#include "engine/angle.hpp"
#include "engine/intersection.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/editor_menu.hpp"
#include "nolimits/main.hpp"
#include "nolimits/signed_low_word.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/supports_owning_multi_object_pick_object.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_point.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

namespace nolimits {
std::uint64_t SupportFreeNodesPickObject::pick_count() const {
    if (owner_supports == nullptr) {
        return 0;
    }
    return signed_low_word(owner_supports->free_nodes.size());
}

bool SupportFreeNodesPickObject::supports_move_type(PickMoveType type, std::uint64_t index) const {
    if (owner_supports == nullptr) {
        return false;
    }
    if (index >= static_cast<std::uint64_t>(signed_low_word(owner_supports->free_nodes.size()))) {
        return false;
    }
    return is_translation_move_type(type);
}

PickChangeFlags SupportFreeNodesPickObject::modification_flags() const {
    return {.flags = 8};
}
}
