#include "nolimits/support_footer_nodes_pick_object.hpp"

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
std::uint64_t SupportFooterNodesPickObject::pick_count() const {
    if (owner_supports == nullptr) {
        return 0;
    }
    return signed_low_word(owner_supports->footer_nodes.size());
}

bool SupportFooterNodesPickObject::supports_move_type(PickMoveType type, std::uint64_t index) const {
    if (owner_supports == nullptr) {
        return false;
    }
    if (index >= static_cast<std::uint64_t>(signed_low_word(owner_supports->footer_nodes.size()))) {
        return false;
    }
    auto const translation = is_translation_move_type(type);
    return translation || type == PickMoveType::rotate_y;
}

PickChangeFlags SupportFooterNodesPickObject::modification_flags() const {
    return {.flags = 8};
}
}
