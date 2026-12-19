#include "nolimits/support_beams_pick_object.hpp"

#include "engine/angle.hpp"
#include "engine/intersection.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/editor_menu.hpp"
#include "nolimits/main.hpp"
#include "nolimits/signed_low_word.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/supports_owning_multi_object_pick_object.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_point.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

namespace nolimits {
std::uint64_t SupportBeamsPickObject::pick_count() const {
    if (owner_supports == nullptr) {
        return 0;
    }
    return signed_low_word(owner_supports->beams.size());
}

bool SupportBeamsPickObject::supports_move_type(PickMoveType type, std::uint64_t index) const {
    if (owner_supports == nullptr) {
        return false;
    }
    return type == PickMoveType::rotate_y && index < static_cast<std::uint64_t>(signed_low_word(owner_supports->beams.size()));
}

engine::Vector3<float> SupportBeamsPickObject::pick_position(std::uint64_t) const {
    return {};
}

PickChangeFlags SupportBeamsPickObject::modification_flags() const {
    return {.flags = 0x1000};
}
}
