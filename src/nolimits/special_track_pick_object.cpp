#include "nolimits/special_track_pick_object.hpp"

#include "engine/allege.hpp"
#include "engine/angle.hpp"
#include "engine/intersection.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/branch_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/editor_menu.hpp"
#include "nolimits/main.hpp"
#include "nolimits/park_bounds.hpp"
#include "nolimits/pick_mementos.hpp"
#include "nolimits/scene_object_memento.hpp"
#include "nolimits/signed_low_word.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_connection.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/transform_frame.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
namespace {
constexpr std::uint64_t SPECIAL_TRACK_FIXED_PICKS = 0x11;

constexpr std::uint64_t special_track_flag_picks = 0xf;

std::int32_t branch_segment_total(std::vector<engine::IntrusivePointer<BranchTrack>> const& branches) {
    auto const count = branches.size();
    auto const low_count = static_cast<std::uint32_t>(count);
    std::int32_t total = 0;
    auto index = std::size_t{0};
    for (std::uint64_t remaining = low_count; remaining != 0; --remaining) {
        ASSERT_VECTOR_INDEX(remaining - 1, count);
        auto const& segments = branches[index]->segmentation.segments;
        total += static_cast<std::int32_t>(segments.size());
        ++index;
    }
    return total;
}
}

std::uint64_t SpecialTrackPickObject::pick_count() const {
    auto const& track = *special_track;
    auto const& branches = track.branch_tracks;
    std::int64_t branch_total = 0;
    if (static_cast<std::int32_t>(branches.size()) >= 1) {
        branch_total = branch_segment_total(branches);
    }
    auto const previous = signed_low_word(track.previous_connections.size());
    auto const next = signed_low_word(track.next_connections.size());
    return static_cast<std::uint64_t>(previous + next + branch_total) + SPECIAL_TRACK_FIXED_PICKS;
}

bool SpecialTrackPickObject::pick_selected(std::uint64_t index) const {
    if (index - special_track_flag_picks < 2) {
        return false;
    }
    if (index < SPECIAL_TRACK_FIXED_PICKS) {
        return index == 0 && special_track_selected;
    }
    auto const& track = *special_track;
    auto const connection_index = index - SPECIAL_TRACK_FIXED_PICKS;
    auto const previous_count = track.previous_connections.size();
    auto const previous_offset = static_cast<std::uint64_t>(signed_low_word(previous_count));
    if (connection_index < previous_offset) {
        auto const at = signed_low_word(connection_index);
        ASSERT_VECTOR_INDEX(static_cast<std::uint64_t>(at), previous_count);
        return track.previous_connections[at].connection_selected;
    }
    auto const next_index = connection_index - previous_offset;
    auto const next_count = track.next_connections.size();
    auto const next_offset = static_cast<std::uint64_t>(signed_low_word(next_count));
    if (next_index < next_offset) {
        auto const at = signed_low_word(next_index);
        ASSERT_VECTOR_INDEX(static_cast<std::uint64_t>(at), next_count);
        return track.next_connections[at].connection_selected;
    }
    auto const& branches = track.branch_tracks;
    auto const branch_count = branches.size();
    if (static_cast<std::int32_t>(branch_count) < 1) {
        return false;
    }
    auto const branch_total = branch_segment_total(branches);
    auto branch_index = next_index - next_offset;
    if (branch_index >= static_cast<std::uint64_t>(static_cast<std::int64_t>(branch_total))) {
        return false;
    }
    ASSERT(!branches.empty());
    auto remaining_index = static_cast<std::int32_t>(branch_index);
    auto branch = branches.begin();
    for (auto remaining = branch_count; remaining != 0; --remaining, ++branch) {
        auto const& segments = (*branch)->segmentation.segments;
        auto const segment_count = static_cast<std::uint64_t>(segments.size());
        if (remaining_index >= 0 && remaining_index < static_cast<std::int32_t>(segment_count)) {
            return segments[static_cast<std::uint32_t>(remaining_index)]->selected;
        }
        remaining_index = static_cast<std::int32_t>(static_cast<std::uint32_t>(remaining_index) - static_cast<std::uint32_t>(segment_count));
    }
    ASSERT(branch != branches.end());
    return false;
}

void SpecialTrackPickObject::set_pick_selected(bool selected, std::uint64_t index) {
    if (index - special_track_flag_picks < 2) {
        return;
    }
    if (index < SPECIAL_TRACK_FIXED_PICKS) {
        special_track_selected = selected;
        return;
    }
    auto& track = *special_track;
    auto const connection_index = index - SPECIAL_TRACK_FIXED_PICKS;
    auto const previous_count = track.previous_connections.size();
    auto const previous_offset = static_cast<std::uint64_t>(signed_low_word(previous_count));
    if (connection_index < previous_offset) {
        auto const at = signed_low_word(connection_index);
        ASSERT_VECTOR_INDEX(static_cast<std::uint64_t>(at), previous_count);
        track.previous_connections[at].connection_selected = selected;
        return;
    }
    auto const next_index = connection_index - previous_offset;
    auto const next_count = track.next_connections.size();
    auto const next_offset = static_cast<std::uint64_t>(signed_low_word(next_count));
    if (next_index < next_offset) {
        auto const at = signed_low_word(next_index);
        ASSERT_VECTOR_INDEX(static_cast<std::uint64_t>(at), next_count);
        track.next_connections[at].connection_selected = selected;
        return;
    }
    auto const& branches = track.branch_tracks;
    auto const branch_count = branches.size();
    if (static_cast<std::int32_t>(branch_count) < 1) {
        return;
    }
    auto const branch_total = branch_segment_total(branches);
    auto const branch_index = next_index - next_offset;
    if (branch_index >= static_cast<std::uint64_t>(static_cast<std::int64_t>(branch_total))) {
        return;
    }
    auto remaining_index = static_cast<std::int32_t>(branch_index);
    Segment* segment = nullptr;
    for (std::uint64_t branch_position = 0; branch_position != static_cast<std::uint32_t>(branch_count); ++branch_position) {
        ASSERT(branch_count != branch_position);
        auto const& segments = branches[branch_position]->segmentation.segments;
        auto const segment_count = static_cast<std::int32_t>(segments.size());
        if (remaining_index >= 0 && remaining_index < segment_count) {
            segment = segments[static_cast<std::uint32_t>(remaining_index)];
            break;
        }
        remaining_index -= segment_count;
    }
    ASSERT(segment != nullptr);
    if (segment->selected == selected) {
        return;
    }
    segment->selected = selected;
    auto* const coaster = track.owner_coaster;
    if (coaster == nullptr) {
        return;
    }
    std::uint32_t const changes = 0x40;
    coaster->add_changes(changes);
}

bool SpecialTrackPickObject::supports_move_type(PickMoveType type, std::uint64_t index) const {
    switch (index) {
    case 0:
        return type >= PickMoveType::translate_free && type <= PickMoveType::rotate_z;
    case 1:
        return type >= PickMoveType::translate_free && type <= PickMoveType::translate_z;
    case 2:
        return type == PickMoveType::translate_x;
    case 3:
        return type == PickMoveType::translate_y;
    case 4:
        return type == PickMoveType::translate_z;
    case 5:
        return type >= PickMoveType::translate_frame_free && type <= PickMoveType::translate_frame_z;
    case 6:
        return type == PickMoveType::translate_frame_x;
    case 7:
        return type == PickMoveType::translate_frame_y;
    case 8:
        return type == PickMoveType::translate_frame_z;
    case 9:
        return type == PickMoveType::rotate_x;
    case 10:
        return type == PickMoveType::rotate_y;
    case 11:
        return type == PickMoveType::rotate_z;
    case 12:
        return type == PickMoveType::rotate_frame_x;
    case 13:
        return type == PickMoveType::rotate_frame_y;
    case 14:
        return type == PickMoveType::rotate_frame_z;
    case 15:
    case 16:
        return type == PickMoveType::activate;
    default:
        return false;
    }
}

namespace {
constexpr std::uint64_t SPECIAL_TRACK_UNAVAILABLE_BASE = 0x11;
}

bool SpecialTrackPickObject::pick_available(std::uint64_t index) const {
    return index - SPECIAL_TRACK_UNAVAILABLE_BASE < ~std::uint64_t{1};
}

std::int64_t SpecialTrackPickObject::previous_connection_pick_index(std::int32_t connection_index) const {
    return static_cast<std::int64_t>(connection_index) + SPECIAL_TRACK_UNAVAILABLE_BASE;
}

std::int64_t SpecialTrackPickObject::next_connection_pick_index(std::int32_t connection_index) const {
    auto const& previous = special_track->previous_connections;
    auto const connection_count = static_cast<std::int32_t>(previous.size());
    return static_cast<std::int64_t>(connection_index) + connection_count + SPECIAL_TRACK_UNAVAILABLE_BASE;
}

PickChangeFlags SpecialTrackPickObject::modification_flags() const {
    return {.flags = 0x10};
}

engine::Matrix4x3rm<double> SpecialTrackPickObject::pick_frame(std::uint64_t) const {
    if (special_track == nullptr) {
        return engine::Matrix4x3rm<double>::identity();
    }
    return special_track->placement_frame;
}

namespace {
constexpr std::uint32_t SPECIAL_TRACK_CHANGES = 2;

constexpr std::uint64_t SPECIAL_TRACK_CONNECTION_OFFSET = 0x11;
}

engine::IntrusivePointer<engine::RefObject> SpecialTrackPickObject::create_pick_memento(std::uint64_t index, std::uint64_t argument) {
    engine::IntrusivePointer<engine::RefObject> result;
    if (index != 0) {
        return result;
    }
    auto const selected = pick_selected(0);
    auto* const memento = new SpecialTrackPickMemento(0, argument, selected);
    memento->payload.position = special_track->placement_position;
    memento->payload.rotation = special_track->placement_rotation;
    memento->payload.frame = special_track->placement_frame;
    memento->payload.locked = special_track->locked;
    result.reset(memento);
    return result;
}

bool SpecialTrackPickObject::restore_pick_memento(engine::RefObject* memento) {
    if (memento == nullptr) {
        report_wrong_memento_class();
    }
    auto const* const restored = dynamic_cast<SpecialTrackPickMemento*>(memento);
    if (restored == nullptr) {
        report_wrong_memento_class();
    }
    if (restored->pick_index != 0) {
        return false;
    }
    auto* const track = special_track;
    track->placement_position = restored->payload.position;
    track->placement_rotation = restored->payload.rotation;
    track->update_placement();
    special_track->locked = restored->payload.locked;
    special_track->owner_coaster->add_changes(SPECIAL_TRACK_CHANGES);
    return true;
}

bool SpecialTrackPickObject::modify_pick(engine::RefObject* memento, PickMoveType type, engine::Vector3<double> const* delta) {
    if (memento == nullptr) {
        report_wrong_memento_class();
    }
    auto const* const restored = dynamic_cast<SpecialTrackPickMemento*>(memento);
    if (restored == nullptr) {
        report_wrong_memento_class();
    }
    if (is_translation_move_type(type)) {
        if (special_track->locked) {
            return false;
        }
        engine::Vector3<double> position = {.x = restored->payload.position.x + delta->x,
                                          .y = restored->payload.position.y + delta->y,
                                          .z = restored->payload.position.z + delta->z};
        clamp_to_park_bounds(position);
        special_track->placement_position = position;
        special_track->update_placement();
        special_track->owner_coaster->add_changes(SPECIAL_TRACK_CHANGES);
        return true;
    }
    if (type >= PickMoveType::rotate_x && type <= PickMoveType::rotate_free) {
        if (special_track->locked) {
            return false;
        }
        special_track->placement_rotation = {.x = restored->payload.rotation.x + delta->x,
                                             .y = restored->payload.rotation.y + delta->y,
                                             .z = restored->payload.rotation.z + delta->z};
        special_track->update_placement();
        special_track->owner_coaster->add_changes(SPECIAL_TRACK_CHANGES);
        return true;
    }
    if (type < PickMoveType::rotate_frame_x || type > PickMoveType::rotate_frame_z) {
        return false;
    }
    if (special_track->locked) {
        return false;
    }
    engine::Vector3<double> const zero_position = {};
    engine::Vector3<double> const unit_scale{.x = 1.0, .y = 1.0, .z = 1.0};
    engine::Matrix4x3rm<double> rotation_frame;
    compose_transform_frame(*delta, zero_position, unit_scale, rotation_frame);
    auto untranslated = restored->payload.frame;
    untranslated.rows[0][3] = 0;
    untranslated.rows[1][3] = 0;
    untranslated.rows[2][3] = 0;
    auto const rotated = untranslated * rotation_frame;
    engine::Vector3<double> rotation;
    engine::Vector3<double> translation;
    engine::Vector3<double> scale;
    decompose_transform_frame(&rotated, &rotation, &translation, &scale);
    special_track->placement_rotation = rotation;
    special_track->update_placement();
    special_track->owner_coaster->add_changes(SPECIAL_TRACK_CHANGES);
    return true;
}

engine::Vector3<float> SpecialTrackPickObject::pick_position(std::uint64_t index) const {
    auto const previous_count = signed_low_word(special_track->previous_connections.size());
    auto const previous_bound = static_cast<std::uint64_t>(previous_count + SPECIAL_TRACK_CONNECTION_OFFSET);
    if (index >= SPECIAL_TRACK_CONNECTION_OFFSET && previous_bound > index) {
        auto const position = special_track->previous_connection_position(static_cast<std::int32_t>(index - SPECIAL_TRACK_CONNECTION_OFFSET));
        return {.x = static_cast<float>(position.x), .y = static_cast<float>(position.y), .z = static_cast<float>(position.z)};
    }
    auto const next_bound = previous_bound + static_cast<std::uint64_t>(signed_low_word(special_track->next_connections.size()));
    if (previous_bound <= index && next_bound > index) {
        auto const position = special_track->next_connection_position(static_cast<std::int32_t>(index - previous_bound));
        return {.x = static_cast<float>(position.x), .y = static_cast<float>(position.y), .z = static_cast<float>(position.z)};
    }
    auto const& placement = special_track->placement_position;
    return {.x = static_cast<float>(placement.x), .y = static_cast<float>(placement.y), .z = static_cast<float>(placement.z)};
}

void SpecialTrackPickObject::activate_pick(std::uint64_t index) {
    special_track->step_state_for_pick(index);
}
}
