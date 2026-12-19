#include "nolimits/track_pick_object.hpp"

#include "engine/angle.hpp"
#include "engine/intersection.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/editor_menu.hpp"
#include "nolimits/main.hpp"
#include "nolimits/signed_low_word.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_point.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace nolimits {
std::uint64_t CustomTrackPickObject::pick_count() const {
    if (base_track == nullptr) {
        return 1;
    }
    return static_cast<std::uint64_t>(signed_low_word(base_track->segmentation.segments.size())) + 1;
}

bool CustomTrackPickObject::is_first_pick(std::uint64_t index) const {
    return index == 0;
}

bool CustomTrackPickObject::is_segment_pick(std::uint64_t index) const {
    return index != 0 && pick_count() > index;
}

bool CustomTrackPickObject::pick_available(std::uint64_t) const {
    return true;
}

void CustomTrackPickObject::set_pick_selected(bool selected, std::uint64_t index) {
    if (index == 0) {
        track_selected = selected;
        return;
    }
    if (base_track == nullptr) {
        return;
    }
    auto& segments = base_track->segmentation.segments;
    auto const limit = signed_low_word(segments.size()) + 1;
    if (static_cast<std::uint64_t>(limit) <= index) {
        return;
    }
    auto* const segment = segments.data()[signed_low_word(static_cast<std::uint32_t>(index) - 1u)];
    if (segment->selected == selected) {
        return;
    }
    segment->selected = selected;
    auto const* const coaster = base_track->coaster();
    if (coaster == nullptr) {
        return;
    }
    std::uint32_t const changes = 0x40;
    const_cast<NLCoaster*>(coaster)->add_changes(changes);
}

bool CustomTrackPickObject::pick_selected(std::uint64_t index) const {
    if (index == 0) {
        return track_selected;
    }
    if (base_track == nullptr) {
        return false;
    }
    auto const& segments = base_track->segmentation.segments;
    auto const limit = signed_low_word(static_cast<std::uint32_t>(segments.size()) + 1u);
    if (index >= static_cast<std::uint64_t>(limit)) {
        return false;
    }
    return segments.data()[signed_low_word(static_cast<std::uint32_t>(index) - 1u)]->selected;
}

PickChangeFlags CustomTrackPickObject::modification_flags() const {
    return {.flags = 0x400040};
}

engine::IntrusivePointer<engine::RefObject> CustomTrackPickObject::create_pick_memento(std::uint64_t, std::uint64_t) {
    return {};
}

bool CustomTrackPickObject::restore_pick_memento(engine::RefObject*) {
    return false;
}

bool CustomTrackPickObject::modify_pick(engine::RefObject*, PickMoveType, engine::Vector3<double> const*) {
    return false;
}

bool CustomTrackPickObject::supports_move_type(PickMoveType, std::uint64_t) const {
    return false;
}

engine::Vector3<float> CustomTrackPickObject::pick_position(std::uint64_t) const {
    return {};
}
}
