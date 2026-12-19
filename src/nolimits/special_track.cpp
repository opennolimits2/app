#include "nolimits/special_track.hpp"

#include "engine/allege.hpp"
#include "engine/angle.hpp"
#include "engine/file_path.hpp"
#include "engine/game_object.hpp"
#include "engine/intersection.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/moving_object.hpp"
#include "engine/scalar_math.hpp"
#include "engine/spline.hpp"
#include "engine/vector.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/brake_device.hpp"
#include "nolimits/branch_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_commands.hpp"
#include "nolimits/coaster_intern.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/command.hpp"
#include "nolimits/commands/compute_restrictions_command.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/park.hpp"
#include "nolimits/section.hpp"
#include "nolimits/segment_section_part.hpp"
#include "nolimits/special_track_connection.hpp"
#include "nolimits/special_track_parameters.hpp"
#include "nolimits/special_track_pick_object.hpp"
#include "nolimits/support_free_nodes.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/switch_sound_slot.hpp"
#include "nolimits/switch_track_fork_special_track.hpp"
#include "nolimits/switch_track_merge_special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/track_tools.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_trigger_listener.hpp"
#include "nolimits/track_trigger_point.hpp"
#include "nolimits/track_tunnel.hpp"
#include "nolimits/transfer_table_special_track.hpp"
#include "nolimits/transform_frame.hpp"
#include "nolimits/transport_device.hpp"
#include "nolimits/various_types.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
namespace {

constexpr std::uint32_t CONNECTION_CHANGED_CHANGES = 0x10;

}

void NLSpecialTrack::release_sockets(std::vector<SpecialTrackConnection>& sockets, std::int32_t branch) {
    for (auto& socket : sockets) {
        if (socket.branch == branch) {
            socket.branch = -1;
        }
    }
}

void NLSpecialTrack::finish_state_change() {
    if (state == applied_state) {
        return;
    }
    applied_state = state;
    if (owner_coaster == nullptr) {
        return;
    }
    owner_coaster->notify_switch_changed(resets_blocks);
}

void NLSpecialTrack::connect_special_track(std::vector<SpecialTrackConnection>& connections, std::int32_t connection, CustomTrack const* track) {
    auto const size = connections.size();
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(connection));
    ASSERT_VECTOR_INDEX(position, size);
    connections[position].track = const_cast<BaseTrack*>(static_cast<BaseTrack const*>(track));
    std::uint32_t const changes = CONNECTION_CHANGED_CHANGES;
    owner_coaster->add_changes(changes);
    auto* const owner = owner_coaster;
    if (owner == nullptr || owner->style == nullptr) {
        return;
    }
    refresh_for_style(owner->style.get());
}

std::size_t NLSpecialTrack::checked_branch_position(std::int32_t branch) const {
    auto const size = branch_tracks.size();
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(branch));
    ASSERT_VECTOR_INDEX(position, size);
    return position;
}

void NLSpecialTrack::advance_position(float time_step, bool decreasing) {
    auto const target = target_state;
    auto const target_position = static_cast<float>(target);
    if (decreasing) {
        position = position - time_step * speed;
        if (!(position <= target_position)) {
            return;
        }
    } else {
        position = time_step * speed + position;
        if (!(position >= target_position)) {
            return;
        }
    }
    position = target_position;
    state = target;
    device->stop_motor();
}

void NLSpecialTrack::connect_previous(std::int32_t connection, CustomTrack const* track) {
    connect_special_track(previous_connections, connection, track);
}

void NLSpecialTrack::connect_next(std::int32_t connection, CustomTrack const* track) {
    connect_special_track(next_connections, connection, track);
}

void NLSpecialTrack::remove_branch_trigger_listener(TrackTriggerListener* listener) {
    for (auto const& branch : branch_tracks) {
        auto const count = branch->track_trigger_point_count();
        for (std::int32_t index = 0; index != count; ++index) {
            branch->track_trigger_point(index)->trigger->erase_last_listener(listener);
        }
    }
}

std::int32_t NLSpecialTrack::add_branch_track(bool named) {
    ASSERT(branch_tracks.size() < std::size_t(INT32_MAX - 1));
    std::string name;
    if (named && owner_coaster != nullptr) {
        name = owner_coaster->unnamed_section_name();
    }
    branch_tracks.push_back(engine::IntrusivePointer<BranchTrack>(new BranchTrack(this, name)));
    if (owner_coaster != nullptr) {
        owner_coaster->rebuild_tracks();
    }
    return static_cast<std::int32_t>(branch_tracks.size()) - 1;
}

BaseTrack* NLSpecialTrack::track_at(std::int32_t index) const {
    auto const size = branch_tracks.size();
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT_VECTOR_INDEX(position, size);
    return branch_tracks[position].get();
}

void NLSpecialTrack::disconnect_branch(std::int32_t branch) {
    auto const position = checked_branch_position(branch);
    auto& own = *branch_tracks[position];
    own.previous_link = BranchLink::none;
    own.next_link = BranchLink::none;
    own.previous_branch = -1;
    own.next_branch = -1;
    auto const count = static_cast<std::int32_t>(branch_tracks.size());
    for (std::int32_t index = 0; index < count; ++index) {
        if (index == branch) {
            continue;
        }
        auto& other = *branch_tracks[index];
        if (other.previous_link == BranchLink::switched && other.previous_branch == branch) {
            other.previous_link = BranchLink::none;
            other.previous_branch = -1;
        }
        if (other.next_link == BranchLink::switched && other.next_branch == branch) {
            other.next_link = BranchLink::none;
            other.next_branch = -1;
        }
    }
    release_sockets(previous_connections, branch);
    release_sockets(next_connections, branch);
}

void NLSpecialTrack::connect_branches(std::int32_t previous_branch, std::int32_t next_branch) {
    auto const previous_position = checked_branch_position(previous_branch);
    auto const next_position = checked_branch_position(next_branch);
    ASSERT(previous_branch != next_branch);
    auto& previous = *branch_tracks[previous_position];
    auto& next = *branch_tracks[next_position];
    previous.next_link = BranchLink::switched;
    previous.next_branch = next_branch;
    next.previous_link = BranchLink::switched;
    next.previous_branch = previous_branch;
    auto const count = static_cast<std::int32_t>(branch_tracks.size());
    for (std::int32_t index = 0; index < count; ++index) {
        auto& other = *branch_tracks[index];
        if (index != previous_branch && other.next_link == BranchLink::switched && other.next_branch == next_branch) {
            other.next_link = BranchLink::none;
            other.next_branch = -1;
        }
        if (index != next_branch && other.previous_link == BranchLink::switched && other.previous_branch == previous_branch) {
            other.previous_link = BranchLink::none;
            other.previous_branch = -1;
        }
    }
    release_sockets(previous_connections, next_branch);
    release_sockets(next_connections, previous_branch);
}

bool NLSpecialTrack::switches_instantly() const {
    return false;
}

void NLSpecialTrack::set_switch_time(float time) {
    auto const valid_time = !(time <= 0x1p-22f) ? time : 1.0f;
    switch_time = valid_time;
    speed = 1.0f / valid_time;
}

std::int32_t NLSpecialTrack::previous_connection_branch(std::int32_t index) const {
    auto const size = previous_connections.size();
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT_VECTOR_INDEX(position, size);
    return previous_connections[position].branch;
}

std::int32_t NLSpecialTrack::next_connection_branch(std::int32_t index) const {
    auto const size = next_connections.size();
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT_VECTOR_INDEX(position, size);
    return next_connections[position].branch;
}

bool NLSpecialTrack::next_connection_target(std::int32_t branch, void const** connected, std::int32_t* connection_index) const {
    auto const branch_size = branch_tracks.size();
    auto const branch_position = static_cast<std::size_t>(static_cast<std::int64_t>(branch));
    ASSERT_VECTOR_INDEX(branch_position, branch_size);
    auto const* const target = branch_tracks[branch_position].get();
    if (target->next_link == BranchLink::switched) {
        if (target->next_branch == -1) {
            return false;
        }
        *connected = nullptr;
        *connection_index = target->next_branch;
        return true;
    }
    if (target->next_link != BranchLink::transfer) {
        return false;
    }
    auto const connection_position = static_cast<std::size_t>(static_cast<std::int64_t>(target->next_branch));
    auto const connection_size = next_connections.size();
    ASSERT_VECTOR_INDEX(connection_position, connection_size);
    auto* const track = next_connections[connection_position].track;
    if (track != nullptr) {
        *connected = track;
        *connection_index = -1;
    }
    return track != nullptr;
}

bool NLSpecialTrack::previous_connection_target(std::int32_t branch, void const** connected, std::int32_t* connection_index) const {
    auto const branch_size = branch_tracks.size();
    auto const branch_position = static_cast<std::size_t>(static_cast<std::int64_t>(branch));
    ASSERT_VECTOR_INDEX(branch_position, branch_size);
    auto const* const target = branch_tracks[branch_position].get();
    if (target->previous_link == BranchLink::switched) {
        if (target->previous_branch == -1) {
            return false;
        }
        *connected = nullptr;
        *connection_index = target->previous_branch;
        return true;
    }
    if (target->previous_link != BranchLink::transfer) {
        return false;
    }
    auto const connection_position = static_cast<std::size_t>(static_cast<std::int64_t>(target->previous_branch));
    auto const connection_size = previous_connections.size();
    ASSERT_VECTOR_INDEX(connection_position, connection_size);
    auto* const track = previous_connections[connection_position].track;
    if (track != nullptr) {
        *connected = track;
        *connection_index = -1;
    }
    return track != nullptr;
}

std::int32_t NLSpecialTrack::branch_index(BranchTrack const* branch) const {
    auto const size = branch_tracks.size();
    if (size == 0) {
        return -1;
    }
    for (std::size_t index = 0; index < size; ++index) {
        if (branch_tracks[index].get() == branch) {
            return static_cast<std::int32_t>(index);
        }
    }
    return -1;
}

void NLSpecialTrack::update(float time_step) {
    if (target_state != state) {
        if (owner_coaster != nullptr && owner_coaster->emergency_stop) {
            if (device->moving) {
                device->stop_motor();
            }
        } else {
            if (switches_instantly()) {
                auto const target = target_state;
                position = static_cast<float>(target);
                state = target;
                if (device->moving) {
                    device->stop_motor();
                }
            } else {
                if (!device->moving) {
                    device->start_motor();
                }
                advance_position(time_step, position > static_cast<float>(target_state));
            }
            moved = true;
            update_eased_position();
            apply_state();
        }
    }
    update_selection();
}

void NLSpecialTrack::update_branch_hosted_objects() {
    for (auto const& branch : branch_tracks) {
        branch->update_hosted_objects();
    }
}

void NLSpecialTrack::update_scene_objects() {
    if (!moved) {
        return;
    }
    moved = false;
    this->update_branch_hosted_objects();
    this->update_sound_positions(true);
}

void NLSpecialTrack::link_table_track(std::int32_t table_branch, std::int32_t state) {
    auto const state_position = static_cast<std::size_t>(static_cast<std::int64_t>(state));
    ASSERT_VECTOR_INDEX(state_position, previous_connections.size());
    auto const table_position = static_cast<std::size_t>(static_cast<std::int64_t>(table_branch));
    ASSERT_VECTOR_INDEX(table_position, branch_tracks.size());
    auto const count = static_cast<std::int32_t>(branch_tracks.size());
    auto& table_track = *branch_tracks[table_position];
    table_track.previous_link = BranchLink::transfer;
    table_track.previous_branch = state;
    previous_connections[state_position].branch = table_branch;
    for (std::int32_t index = 0; index < count; ++index) {
        if (index == table_branch) {
            continue;
        }
        auto& other = *branch_tracks[static_cast<std::size_t>(index)];
        if (other.previous_link == BranchLink::transfer && other.previous_branch == state) {
            other.previous_link = BranchLink::none;
            other.previous_branch = -1;
        }
    }
    ASSERT_VECTOR_INDEX(state_position, next_connections.size());
    table_track.next_link = BranchLink::transfer;
    table_track.next_branch = state;
    next_connections[state_position].branch = table_branch;
    for (std::int32_t index = 0; index < count; ++index) {
        if (index == table_branch) {
            continue;
        }
        auto& other = *branch_tracks[static_cast<std::size_t>(index)];
        if (other.next_link == BranchLink::transfer && other.next_branch == state) {
            other.next_link = BranchLink::none;
            other.next_branch = -1;
        }
    }
}

NLSpecialTrack::NLSpecialTrack(char const* name_text) : track_name(name_text) {
    device = std::make_unique<SwitchTrackDevice>();
    engine::Vector3<double> const unit_scale{.x = 1.0, .y = 1.0, .z = 1.0};
    engine::Matrix4x3rm<double> composed;
    compose_transform_frame(placement_rotation, placement_position, unit_scale, composed);
    placement_frame = composed;
    auto const heartline_offset =
        owner_coaster != nullptr ? owner_coaster->heartline_offset(owner_coaster->style.get()) : engine::Vector2<double>{};
    frame = placement_frame;
    frame.translate_locally_xy(-heartline_offset.x, -heartline_offset.y);
    this->update_branch_hosted_objects();
    auto* const created_pick_object = new SpecialTrackPickObject;
    created_pick_object->special_track = this;
    pick_object.reset(created_pick_object);
}

NLSpecialTrack::~NLSpecialTrack() {
    auto const branch_count = static_cast<std::int32_t>(branch_tracks.size());
    for (std::int32_t branch = 0; branch < branch_count; ++branch) {
        disconnect_branch(branch);
    }
    for (auto const& branch : branch_tracks) {
        branch->special_track = nullptr;
    }
    branch_tracks.clear();
    if (owner_coaster != nullptr) {
        owner_coaster->collect_tracks(owner_coaster->tracks);
    }
    pick_object.reset();
    release_hosted_objects();
    device.reset();
}

void NLSpecialTrack::set_placement(engine::Vector3<double> const& new_position, engine::Vector3<double> const& new_rotation) {
    placement_position = new_position;
    placement_rotation = new_rotation;
    engine::Vector3<double> const unit_scale{.x = 1.0, .y = 1.0, .z = 1.0};
    engine::Matrix4x3rm<double> composed;
    compose_transform_frame(new_rotation, new_position, unit_scale, composed);
    placement_frame = composed;
    auto const heartline_offset = owner_coaster != nullptr ? owner_coaster->heartline_offset(owner_coaster->style.get()) : engine::Vector2<double>{};
    frame = placement_frame;
    frame.translate_locally_xy(-heartline_offset.x, -heartline_offset.y);
    this->update_branch_hosted_objects();
}

void NLSpecialTrack::set_name(std::string const& new_name) {
    name() = new_name;
}

void NLSpecialTrack::set_owner(NLCoaster* coaster) {
    owner_coaster = coaster;
    if (coaster == nullptr) {
        return;
    }
    engine::JobState job;
    apply_style(&job, nullptr, nullptr, coaster->style.get());
}

void NLSpecialTrack::resize_connection_vector(std::vector<SpecialTrackConnection>& connections, std::size_t count,
                                              NLSpecialTrack const* CustomTrack::*special_track_slot, std::int32_t CustomTrack::*connection_index_slot) {
    while (connections.size() > count) {
        auto* const base_track = connections.back().track;
        if (base_track != nullptr) {
            auto* const custom_track = static_cast<CustomTrack*>(base_track);
            custom_track->*special_track_slot = nullptr;
            custom_track->*connection_index_slot = -1;
            std::uint32_t const changes = CONNECTION_CHANGED_CHANGES;
            const_cast<NLCoaster*>(custom_track->owner_coaster)->add_changes(changes);
        }
        connections.pop_back();
    }
    auto const size = connections.size();
    if (size < count) {
        SpecialTrackConnection unconnected{.frame = engine::Matrix4x3rm<double>::identity(), .track = nullptr, .branch = -1};
        connections.insert(connections.end(), count - size, unconnected);
    }
}

bool NLSpecialTrack::resize_connections(std::int32_t socket_count, std::int32_t plug_count) {
    if ((socket_count | plug_count) < 0) {
        return false;
    }
    resize_connection_vector(previous_connections, static_cast<std::uint32_t>(socket_count), &CustomTrack::next_special_track,
                             &CustomTrack::next_connection_index);
    resize_connection_vector(next_connections, static_cast<std::size_t>(plug_count), &CustomTrack::previous_special_track,
                             &CustomTrack::previous_connection_index);
    return true;
}

void NLSpecialTrack::release_hosted_objects() {
    for (auto const& object : hosted_objects) {
        object->remove_from_octree();
    }
    hosted_objects.clear();
}

void NLSpecialTrack::apply_style(engine::JobState*, NLCommand*, CoasterStyle const*, CoasterStyle const*) {}

void NLSpecialTrack::apply_style_change_offset(engine::JobState* job, NLCommand* preceding, CoasterStyle const* previous_style,
                                               CoasterStyle const* style) {
    if (previous_style == nullptr || style == nullptr || preceding == nullptr || previous_style == style) {
        return;
    }
    if (owner_coaster == nullptr) {
        return;
    }
    auto const previous_offset = owner_coaster->heartline_offset(previous_style);
    auto const offset = owner_coaster->heartline_offset(style);
    engine::Vector2<double> const difference{.x = previous_offset.x - offset.x, .y = previous_offset.y - offset.y};
    if (difference.x == 0.0 && difference.y == 0.0) {
        return;
    }
    auto* const park = owner_coaster->park;
    if (park == nullptr) {
        return;
    }
    auto const coaster_index = park->coaster_index(owner_coaster);
    auto const special_track_index = owner_coaster->special_track_index(this);
    auto const command = create_special_track_change_style_offset_command(park, coaster_index, special_track_index, difference);
    preceding->add_preceding(job, command.get());
}

namespace {
constexpr double TANGENT_SCALE = 0.3;

}

void TransferTableSpecialTrack::refresh_for_style(CoasterStyle const* style) {
    auto* const track_style = style->track_style.get();
    parameters().assign(track_style->special_tracks);
    SectionSettings section_settings;
    SegmentSettings segment_storage;
    auto* const segment_settings = &segment_storage;
    auto const had_old_branches = !branch_tracks.empty();
    if (had_old_branches) {
        auto& template_part = branch_tracks.front()->segment_section_part();
        section_settings = template_part.section.settings;
        *segment_settings = template_part.segment.settings;
    }
    section_settings.type = SectionType::brake;
    section_settings.brake_mode = BrakeMode::block;
    section_settings.extra_block_length = 0;
    if (branch_tracks.empty() && transfer_mode == SpecialTrackType::tilt_track) {
        section_settings.trigger_train_position = 1;
        section_settings.trim_speed = 250.0 / 9.0;
        section_settings.trigger_section_position = 0.5;
    }
    NLSpecialTrack::resize_connections(table_state_count, table_state_count);
    auto* const listener = static_cast<TrackTriggerListener*>(this);
    remove_branch_trigger_listener(listener);
    auto const old_branch_count = static_cast<std::int32_t>(branch_tracks.size());
    if (old_branch_count >= 1) {
        for (std::int32_t branch = 0; branch < old_branch_count; ++branch) {
            disconnect_branch(branch);
        }
    }
    for (auto const& branch : branch_tracks) {
        branch->special_track = nullptr;
    }
    branch_tracks.clear();
    if (owner_coaster != nullptr) {
        owner_coaster->collect_tracks(owner_coaster->tracks);
    }
    switched_links = false;
    table_branch = -1;
    auto const lane_count = table_state_count;
    if (lane_count >= 1) {
        auto const last_lane = static_cast<double>(lane_count - 1);
        for (std::int32_t lane = 0; lane < lane_count; ++lane) {
            float lateral_offset = 0;
            if (transfer_mode != SpecialTrackType::tilt_track) {
                auto const centered_lane = static_cast<double>(lane) + last_lane * -0.5;
                lateral_offset = static_cast<float>(centered_lane * lane_spacing);
            }
            auto const half_length = table_length * 0.5;
            auto const negative_half_length = table_length * -0.5;
            engine::Vector3<double> up = {.x = 0.0, .y = 1.0, .z = 0};
            engine::Vector3<double> direction = {.x = 0, .y = 0, .z = -1.0};
            auto const lateral = static_cast<double>(lateral_offset);
            engine::Vector3<double> table_start = {.x = lateral, .y = 0, .z = negative_half_length};
            engine::Vector3<double> table_end = {.x = lateral, .y = 0, .z = half_length};
            if (transfer_mode == SpecialTrackType::tilt_track && lane == 1) {
                engine::Matrix4x4<double> rotation;
                rotation.set_rotation_around_x(-engine::radians(drop_angle));
                up = rotation.rotate_vector(up);
                direction = rotation.rotate_vector(direction);
                table_end = rotation.transform_point(table_end);
                table_start = rotation.transform_point(table_start);
            }
            auto const previous_size = previous_connections.size();
            ASSERT(previous_size > static_cast<std::size_t>(lane));
            auto& previous_connection = previous_connections[lane];
            previous_connection.special_lane = transfer_mode == SpecialTrackType::tilt_track && lane == 0;
            build_inverse_look_at_frame(table_end, direction, up, previous_connection.frame);
            auto const next_size = next_connections.size();
            ASSERT(next_size > static_cast<std::size_t>(lane));
            auto& next_connection = next_connections[lane];
            next_connection.special_lane = transfer_mode == SpecialTrackType::tilt_track && lane == 1;
            build_inverse_look_at_frame(table_start, direction, up, next_connection.frame);
            if (lane != 0) {
                continue;
            }
            auto const tangent_z = direction.z * TANGENT_SCALE * table_length;
            auto const tangent_x = direction.x * TANGENT_SCALE * table_length;
            auto const tangent_y = direction.y * TANGENT_SCALE * table_length;
            std::array<engine::Vector3<double>, 4> bezier = {{
                {.x = 0, .y = 0, .z = half_length},
                {.x = tangent_x + 0.0, .y = tangent_y + 0.0, .z = half_length + tangent_z},
                {.x = 0.0 - tangent_x, .y = 0.0 - tangent_y, .z = negative_half_length - tangent_z},
                {.x = 0, .y = 0, .z = negative_half_length},
            }};
            table_branch = add_branch_track(true);
            auto* const branch = branch_tracks[table_branch].get();
            branch->set_bezier_points(up, 4, bezier.data());
            branch->movable_branch = true;
            branch->end_laterals = {0.016, 0.016};
            section_settings.type = SectionType::brake;
            section_settings.brake_mode = BrakeMode::block;
            section_settings.extra_block_length = 0;
            auto& branch_part = branch->segment_section_part();
            if (!had_old_branches) {
                section_settings.name() = branch_part.section.settings.name();
            }
            branch_part.section.apply_settings(section_settings);
            branch_part.segment.settings = *segment_settings;
            branch_part.section.devices_enabled = true;
            auto start_trigger = branch->create_trigger(0.0);
            start_trigger->add_listener(listener);
            sound_slots[0].trigger = std::move(start_trigger);
            auto end_trigger = branch->create_trigger(1.0);
            end_trigger->add_listener(listener);
            sound_slots[1].trigger = std::move(end_trigger);
        }
    }
    auto const entry = entry_state();
    state = entry;
    applied_state = -1;
    target_state = entry;
    position = static_cast<float>(entry);
    eased_position = static_cast<float>(entry);
    apply_state();
    update_branch_hosted_objects();
    update_sound_positions(true);
}

namespace {
using Point = engine::Vector3<double>;

constexpr std::size_t BRANCH_SNAPSHOT_LIMIT = 5;

}

struct BranchSnapshots {
    std::array<SectionSettings, BRANCH_SNAPSHOT_LIMIT> sections;
    std::array<SegmentSettings, BRANCH_SNAPSHOT_LIMIT> segments;
};

namespace {

struct SwitchGeometry {
    bool merge = false;
    SwitchMotion motion = SwitchMotion::shift;
    bool swing_radii_enabled = false;
    std::array<Point, 8> points;
    Point direction_a;
    Point direction_b;
    Point forward = {.x = 0.0, .y = 0.0, .z = -1.0};
    Point up = {.x = 0.0, .y = 1.0, .z = 0.0};
    double handle_length = 0;
    double shift_tangent = 0;
    double connection_offset = 0;
    double connection_length = 0;
    double end_radius = 0;
    double circle_radius = 0;
    double first_slope = 0;
    double second_slope = 0;
    double first_straight_length = 0;
    double second_straight_length = 0;
};

std::array<Point, 4> bezier_between(bool from_first, Point const& first, Point const& first_handle, Point const& second,
                                    Point const& second_handle) {
    if (from_first) {
        return {first, first + first_handle, second - second_handle, second};
    }
    return {second, second + second_handle, first - first_handle, first};
}

std::array<Point, 7> shift_bezier(SwitchGeometry const& geometry, Point const& tip, Point const& middle, Point const& direction) {
    auto const& hub = geometry.points[0];
    auto const tangent_handle = (direction * geometry.shift_tangent) * TANGENT_SCALE;
    auto const arc_handle = direction * geometry.handle_length;
    auto const hub_handle = geometry.forward * geometry.handle_length;
    if (!geometry.merge) {
        return {hub, hub + hub_handle, middle - arc_handle, middle, middle + tangent_handle, tip - tangent_handle, tip};
    }
    return {tip, tip + tangent_handle, middle - tangent_handle, middle, middle + arc_handle, hub - hub_handle, hub};
}

void store_switch_radii(BranchTrack& branch, SwitchGeometry const& geometry) {
    branch.end_radii[0] = geometry.end_radius;
    branch.end_radii[1] = geometry.circle_radius;
    branch.end_radii[2] = geometry.end_radius;
    branch.end_radii[3] = -geometry.circle_radius;
}

void store_connection_radii(BranchTrack& branch, SwitchGeometry const& geometry, bool first_pair) {
    if (first_pair) {
        branch.end_radii[0] = -geometry.end_radius;
        branch.end_radii[1] = -geometry.circle_radius;
        return;
    }
    branch.end_radii[2] = -geometry.end_radius;
    branch.end_radii[3] = geometry.circle_radius;
}

void build_switch_branch(BranchTrack& branch, SwitchGeometry const& geometry, bool straight, Point const& tip, Point const& middle,
                         Point const& direction, double straight_length, double end_slope) {
    auto const& hub = geometry.points[0];
    if (straight) {
        auto const handle = (direction * straight_length) * TANGENT_SCALE;
        auto const curve = bezier_between(!geometry.merge, hub, handle, tip, handle);
        branch.set_bezier_points(geometry.up, 4, curve.data());
    } else if (geometry.motion == SwitchMotion::swing) {
        auto const curve = bezier_between(!geometry.merge, hub, geometry.forward * geometry.handle_length, tip, direction * geometry.handle_length);
        branch.set_bezier_points(geometry.up, 4, curve.data());
    } else if (geometry.motion == SwitchMotion::roll) {
        auto const curve = bezier_between(!geometry.merge, hub, geometry.forward * geometry.handle_length, tip, direction * geometry.handle_length);
        branch.end_slopes_and_shifts[geometry.merge ? 2 : 3] = end_slope;
        branch.set_bezier_points(geometry.up, 4, curve.data());
    } else {
        auto const curve = shift_bezier(geometry, tip, middle, direction);
        branch.end_slopes_and_shifts[geometry.merge ? 0 : 1] = end_slope;
        branch.set_bezier_points(geometry.up, 7, curve.data());
    }
    if (geometry.motion == SwitchMotion::swing && geometry.swing_radii_enabled) {
        store_switch_radii(branch, geometry);
    }
}

void attach_trigger(BranchTrack& branch, double position, TrackTriggerListener* listener, engine::IntrusivePointer<NLTrackTrigger>& slot) {
    auto trigger = branch.create_trigger(position);
    trigger->add_listener(listener);
    slot = std::move(trigger);
}

void finish_switch_branch(BranchTrack& branch, CoasterStyle const* style, TrackTriggerListener* listener,
                          engine::IntrusivePointer<NLTrackTrigger>& start_slot, engine::IntrusivePointer<NLTrackTrigger>& end_slot) {
    auto const feature = style->track_style->has_feature(1, nullptr);
    auto const end_lateral = feature == 0 ? 0.016 : 0.0;
    branch.end_laterals = {end_lateral, end_lateral};
    attach_trigger(branch, 0.0, listener, start_slot);
    attach_trigger(branch, 1.0, listener, end_slot);
}

double circumscribed_radius(Point const& first, Point const& second, Point const& third) {
    auto const length_first_second = engine::length(first - second);
    auto const length_second_third = engine::length(second - third);
    auto const length_third_first = engine::length(third - first);
    auto const minimum_x = std::min(first.x, std::min(second.x, third.x));
    auto const maximum_x = std::max(first.x, std::max(second.x, third.x));
    auto const minimum_z = std::min(first.z, std::min(second.z, third.z));
    auto const maximum_z = std::max(first.z, std::max(second.z, third.z));
    auto const spread = (maximum_x - minimum_x) * (maximum_z - minimum_z);
    return length_third_first * (length_first_second * length_second_third) / (spread * 0.5 * 4.0);
}

Point swing_pivot(SwitchGeometry const& geometry, SwitchTrackSides kind, double half_width, double radius) {
    auto const& first = geometry.points[0];
    auto const& second = geometry.points[1];
    auto const& third = geometry.points[2];
    auto const ratio = kind == SwitchTrackSides::straight_and_left || kind == SwitchTrackSides::straight_and_right
                           ? (radius - half_width) / (half_width + radius)
                           : radius / (half_width + radius);
    auto const clamped = ratio > 0.0 ? std::fmin(ratio, 1.0) : 0.0;
    auto const sine_of_arccosine = std::sin(std::acos(clamped));
    Point const normal = engine::normalized(engine::fused_cross(third - second, third - first));
    Point target = third;
    if (kind == SwitchTrackSides::straight_and_right) {
        target = second;
    } else if (kind != SwitchTrackSides::straight_and_left) {
        target = {.x = (second.x + third.x) * 0.5, .y = (second.y + third.y) * 0.5, .z = (second.z + third.z) * 0.5};
    }
    engine::Matrix4x4<double> view;
    view.set_look_at(first.x, first.y, first.z, target.x, target.y, target.z, normal.x, normal.y, normal.z);
    engine::invert_matrix4x4(view, view);
    Point local = {.x = 0.0, .y = 0.0, .z = sine_of_arccosine * -(half_width + radius)};
    if (kind == SwitchTrackSides::straight_and_left) {
        local.x = -half_width;
    } else if (kind == SwitchTrackSides::straight_and_right) {
        local.x = half_width;
    }
    return view.transform_point(local);
}
}

void NLSpecialTrack::capture_branch_settings(BranchSnapshots& snapshots) const {
    auto const count = std::min(static_cast<std::int32_t>(branch_tracks.size()), static_cast<std::int32_t>(BRANCH_SNAPSHOT_LIMIT));
    for (std::int32_t index = 0; index < count; ++index) {
        auto const position = static_cast<std::size_t>(index);
        ASSERT_VECTOR_INDEX(position, branch_tracks.size());
        auto const& part = branch_tracks[position]->segment_section_part();
        snapshots.sections[position] = part.section.settings;
        snapshots.segments[position] = part.segment.settings;
    }
}

BranchTrack& NLSpecialTrack::restore_branch(BranchSnapshots& snapshots, std::int32_t index) {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    auto& branch = *branch_tracks[position];
    auto& part = branch.segment_section_part();
    part.section.apply_settings(snapshots.sections[position]);
    part.segment.settings = snapshots.segments[position];
    return branch;
}

void NLSpecialTrack::unlink_previous_connection(std::int32_t state) {
    auto const state_position = static_cast<std::size_t>(static_cast<std::int64_t>(state));
    ASSERT_VECTOR_INDEX(state_position, previous_connections.size());
    previous_connections[state_position].branch = -1;
    for (auto const& other : branch_tracks) {
        if (other->previous_link == BranchLink::transfer && other->previous_branch == state) {
            other->previous_link = BranchLink::none;
            other->previous_branch = -1;
        }
    }
}

void NLSpecialTrack::unlink_next_connection(std::int32_t state) {
    auto const state_position = static_cast<std::size_t>(static_cast<std::int64_t>(state));
    ASSERT_VECTOR_INDEX(state_position, next_connections.size());
    next_connections[state_position].branch = -1;
    for (auto const& other : branch_tracks) {
        if (other->next_link == BranchLink::transfer && other->next_branch == state) {
            other->next_link = BranchLink::none;
            other->next_branch = -1;
        }
    }
}

void NLSpecialTrack::link_previous_connection(std::int32_t state, std::int32_t branch) {
    auto const state_position = static_cast<std::size_t>(static_cast<std::int64_t>(state));
    ASSERT_VECTOR_INDEX(state_position, previous_connections.size());
    auto const branch_position = static_cast<std::size_t>(static_cast<std::int64_t>(branch));
    ASSERT_VECTOR_INDEX(branch_position, branch_tracks.size());
    auto& linked = *branch_tracks[branch_position];
    linked.previous_link = BranchLink::transfer;
    linked.previous_branch = state;
    previous_connections[state_position].branch = branch;
    auto const count = static_cast<std::int32_t>(branch_tracks.size());
    for (std::int32_t index = 0; index < count; ++index) {
        if (index == branch) {
            continue;
        }
        auto& other = *branch_tracks[static_cast<std::size_t>(index)];
        if (other.previous_link == BranchLink::transfer && other.previous_branch == state) {
            other.previous_link = BranchLink::none;
            other.previous_branch = -1;
        }
    }
}

void NLSpecialTrack::link_next_connection(std::int32_t state, std::int32_t branch) {
    auto const branch_position = static_cast<std::size_t>(static_cast<std::int64_t>(branch));
    ASSERT_VECTOR_INDEX(branch_position, branch_tracks.size());
    auto const state_position = static_cast<std::size_t>(static_cast<std::int64_t>(state));
    ASSERT_VECTOR_INDEX(state_position, next_connections.size());
    auto& linked = *branch_tracks[branch_position];
    linked.next_link = BranchLink::transfer;
    linked.next_branch = state;
    next_connections[state_position].branch = branch;
    auto const count = static_cast<std::int32_t>(branch_tracks.size());
    for (std::int32_t index = 0; index < count; ++index) {
        if (index == branch) {
            continue;
        }
        auto& other = *branch_tracks[static_cast<std::size_t>(index)];
        if (other.next_link == BranchLink::transfer && other.next_branch == state) {
            other.next_link = BranchLink::none;
            other.next_branch = -1;
        }
    }
}

void SwitchTrackSpecialTrack::rebuild_branches(CoasterStyle const* style, bool merge) {
    BranchSnapshots snapshots;
    SwitchGeometry geometry;
    geometry.merge = merge;
    geometry.motion = motion;
    auto const* const track_style = style->track_style.get();
    auto const& parameters = track_style->special_tracks;
    auto const track_width = track_style->core.track_width;
    shift_length = parameters.shift_distance;
    auto const switch_width = parameters.switch_width != 0.0 ? parameters.switch_width : track_width;
    capture_branch_settings(snapshots);
    auto const kind = mirrored;
    auto const half_width = track_width * 0.5;
    double switch_angle;
    double radius;
    double first_source = 0.0;
    double second_source = 0.0;
    if (kind == SwitchTrackSides::straight_and_left) {
        switch_angle = parameters.switch_one_sided_angle;
        radius = parameters.switch_one_sided_radius;
        first_source = motion == SwitchMotion::swing ? 0.0 : switch_angle;
    } else if (kind == SwitchTrackSides::straight_and_right) {
        switch_angle = parameters.switch_one_sided_angle;
        radius = parameters.switch_one_sided_radius;
        second_source = motion == SwitchMotion::swing ? 0.0 : switch_angle;
    } else {
        switch_angle = parameters.switch_two_sided_angle;
        radius = parameters.switch_two_sided_radius;
        first_source = motion == SwitchMotion::swing ? 0.0 : switch_angle;
        second_source = first_source;
    }
    geometry.first_slope = merge ? first_source : -first_source;
    geometry.second_slope = merge ? -second_source : second_source;
    auto const sine = std::sin(switch_angle);
    auto const cosine = std::cos(switch_angle);
    double shift_tangent = 0.0;
    if (motion != SwitchMotion::roll && motion != SwitchMotion::swing) {
        shift_tangent = half_width * std::tan(switch_angle);
    }
    geometry.shift_tangent = shift_tangent;
    geometry.connection_offset = parameters.connection_offset;
    geometry.connection_length = shift_tangent + parameters.connection_length;
    auto const sine_shift = sine * shift_tangent;
    auto const cosine_shift = cosine * shift_tangent;
    auto const one_minus_cosine = 1.0 - cosine;
    auto const radius_sine = radius * sine;
    auto const straight_offset = [&]() {
        if (motion == SwitchMotion::swing) {
            auto const doubled_radius = radius + radius;
            return doubled_radius * std::tan(switch_angle * 0.5);
        }
        if (motion == SwitchMotion::roll) {
            return switch_angle * (half_width + radius);
        }
        return radius * sine + cosine * shift_tangent;
    };
    auto& points = geometry.points;
    if (kind == SwitchTrackSides::straight_and_right) {
        auto const offset = straight_offset();
        points[1] = {.x = 0.0, .y = 0.0, .z = merge ? offset : -offset};
        geometry.first_straight_length = std::abs(points[0].z - points[1].z);
        points[3] = points[1];
        geometry.direction_b = {.x = 0.0, .y = 0.0, .z = -1.0};
    } else {
        points[3] = {.x = one_minus_cosine * -radius, .y = 0.0, .z = merge ? radius_sine : -radius_sine};
        if (merge) {
            geometry.direction_b = {.x = sine, .y = 0.0, .z = -cosine};
            auto const lateral_y = 0.0 * shift_tangent;
            points[1] = {.x = points[3].x - sine_shift, .y = 0.0 - lateral_y, .z = points[3].z + cosine_shift};
        } else {
            geometry.direction_b = {.x = -sine, .y = 0.0, .z = -cosine};
            auto const lateral_y = shift_tangent * 0.0;
            points[1] = {.x = points[3].x - sine_shift, .y = lateral_y + 0.0, .z = points[3].z - cosine_shift};
        }
    }
    if (kind == SwitchTrackSides::straight_and_left) {
        auto const offset = straight_offset();
        points[2] = {.x = 0.0, .y = 0.0, .z = merge ? offset : -offset};
        geometry.second_straight_length = std::abs(points[0].z - points[2].z);
        points[4] = points[2];
        geometry.direction_a = {.x = 0.0, .y = 0.0, .z = -1.0};
    } else {
        points[4] = {.x = radius * one_minus_cosine, .y = 0.0, .z = merge ? radius_sine : -radius_sine};
        if (merge) {
            geometry.direction_a = {.x = -sine, .y = 0.0, .z = -cosine};
            auto const lateral_y = shift_tangent * 0.0;
            points[2] = {.x = sine_shift + points[4].x, .y = 0.0 - lateral_y, .z = cosine_shift + radius_sine};
        } else {
            geometry.direction_a = {.x = sine, .y = 0.0, .z = -cosine};
            auto const lateral_y = shift_tangent * 0.0;
            points[2] = {.x = sine_shift + points[4].x, .y = lateral_y + 0.0, .z = -radius_sine - cosine_shift};
        }
    }
    if (merge) {
        points[5] = points[0] + geometry.forward * parameters.connection_offset;
        points[6] = points[1] - geometry.direction_b * geometry.connection_length;
        points[7] = points[2] - geometry.direction_a * geometry.connection_length;
    } else {
        points[5] = points[0] - geometry.forward * parameters.connection_offset;
        points[6] = points[1] + geometry.direction_b * geometry.connection_length;
        points[7] = points[2] + geometry.direction_a * geometry.connection_length;
    }
    auto lowest = std::min(points[0].z, points[1].z);
    auto highest = std::max(points[0].z, points[1].z);
    for (std::size_t index = 2; index < points.size(); ++index) {
        lowest = std::min(lowest, points[index].z);
        highest = std::max(highest, points[index].z);
    }
    auto const center = lowest + (highest - lowest) * 0.5;
    for (auto& point : points) {
        point.z = point.z - center;
    }
    negated_end_height_sum = -(points[0].z + points[1].z);
    geometry.swing_radii_enabled = !parameters.fixed_swing_pivot;
    if (motion == SwitchMotion::swing) {
        pivot.x = 0.0;
        pivot.y = 0.0;
        if (geometry.swing_radii_enabled) {
            geometry.circle_radius = circumscribed_radius(points[0], points[1], points[2]);
            pivot.z = merge ? points[0].z + geometry.circle_radius : points[0].z - geometry.circle_radius;
        } else {
            pivot.z = 0.0;
            pivot = swing_pivot(geometry, kind, half_width, radius);
        }
        double swing_angle;
        if (parameters.fixed_swing_angle) {
            swing_angle = parameters.swing_angle;
        } else {
            auto const one_sided = mirrored == SwitchTrackSides::straight_and_left || mirrored == SwitchTrackSides::straight_and_right;
            swing_angle = one_sided ? switch_angle * 0.5 : switch_angle;
        }
        angle = swing_angle;
        if (merge) {
            angle = -swing_angle;
        }
    } else if (motion == SwitchMotion::roll) {
        pivot.x = 0.0;
        pivot.y = parameters.vert_rotation_center_offset_y;
        pivot.z = 0.0;
        angle = !track_style->core.inverted ?-engine::radians(180.0) : engine::radians(180.0);
    } else {
        pivot = {.x = 0.0, .y = 0.0, .z = 0.0};
        angle = 0.0;
    }
    geometry.end_radius = std::sqrt(engine::squared(switch_width * 0.5) + engine::squared(geometry.circle_radius));
    auto const build_frame = [&](std::vector<SpecialTrackConnection>& connections, std::size_t position, Point const& eye, Point const& direction) {
        ASSERT(connections.size() > position);
        auto& connection = connections[position];
        connection.special_lane = true;
        build_inverse_look_at_frame(eye, direction, geometry.up, connection.frame);
    };
    if (merge) {
        NLSpecialTrack::resize_connections(2, 1);
        build_frame(next_connections, 0, points[5], geometry.forward);
        build_frame(previous_connections, 0, points[6], geometry.direction_b);
        build_frame(previous_connections, 1, points[7], geometry.direction_a);
    } else {
        NLSpecialTrack::resize_connections(1, 2);
        build_frame(previous_connections, 0, points[5], geometry.forward);
        build_frame(next_connections, 0, points[6], geometry.direction_b);
        build_frame(next_connections, 1, points[7], geometry.direction_a);
    }
    geometry.handle_length = std::tan(switch_angle * 0.25) * 0x1.55182a9930bep0 * radius;
    auto* const listener = static_cast<TrackTriggerListener*>(this);
    remove_branch_trigger_listener(listener);
    auto const old_branch_count = static_cast<std::int32_t>(branch_tracks.size());
    if (old_branch_count >= 1) {
        for (std::int32_t branch = 0; branch < old_branch_count; ++branch) {
            disconnect_branch(branch);
        }
    }
    for (auto const& branch : branch_tracks) {
        branch->special_track = nullptr;
    }
    branch_tracks.clear();
    if (owner_coaster != nullptr) {
        owner_coaster->rebuild_tracks();
    }
    first_branch_index = -1;
    second_branch_index = -1;
    first_connection_index = -1;
    second_connection_index = -1;
    shared_connection_index = -1;
    first_branch_index = add_branch_track(false);
    auto& first_branch_track = restore_branch(snapshots, first_branch_index);
    first_branch_track.movable_branch = true;
    build_switch_branch(first_branch_track, geometry, kind == SwitchTrackSides::straight_and_right, points[1], points[3], geometry.direction_b,
                        geometry.first_straight_length,
                        geometry.first_slope);
    finish_switch_branch(first_branch_track, style, listener, sound_slots[0].trigger, sound_slots[2].trigger);
    second_branch_index = add_branch_track(false);
    auto& second_branch_track = restore_branch(snapshots, second_branch_index);
    second_branch_track.movable_branch = true;
    build_switch_branch(second_branch_track, geometry, kind == SwitchTrackSides::straight_and_left, points[2], points[4], geometry.direction_a,
                        geometry.second_straight_length,
                        geometry.second_slope);
    finish_switch_branch(second_branch_track, style, listener, sound_slots[1].trigger, sound_slots[3].trigger);
    auto const build_shared_branch = [&]() {
        shared_connection_index = add_branch_track(false);
        auto& branch = restore_branch(snapshots, shared_connection_index);
        auto const handle = (geometry.forward * geometry.connection_offset) * TANGENT_SCALE;
        auto const curve = bezier_between(merge, points[0], handle, points[5], handle);
        branch.set_bezier_points(geometry.up, 4, curve.data());
        if (geometry.motion == SwitchMotion::swing && geometry.swing_radii_enabled) {
            store_connection_radii(branch, geometry, merge);
        }
    };
    auto const build_exit_branch = [&](std::int32_t& index_field, Point const& first, Point const& second, Point const& direction, double slope) {
        index_field = add_branch_track(false);
        auto& branch = restore_branch(snapshots, index_field);
        auto const handle = (direction * geometry.connection_length) * TANGENT_SCALE;
        auto const curve = bezier_between(!merge, first, handle, second, handle);
        branch.set_bezier_points(geometry.up, 4, curve.data());
        if (geometry.motion == SwitchMotion::swing) {
            if (geometry.swing_radii_enabled) {
                store_connection_radii(branch, geometry, !merge);
            }
        } else if (geometry.motion == SwitchMotion::roll) {
            branch.end_slopes_and_shifts[merge ? 3 : 2] = slope;
        } else {
            branch.end_slopes_and_shifts[merge ? 1 : 0] = slope;
        }
    };
    auto& shared_connections = merge ? next_connections : previous_connections;
    if (shared_connections.front().track == nullptr) {
        if (merge) {
            unlink_next_connection(0);
        } else {
            unlink_previous_connection(0);
        }
    } else {
        build_shared_branch();
        if (merge) {
            link_next_connection(0, shared_connection_index);
        } else {
            link_previous_connection(0, shared_connection_index);
        }
    }
    auto& exit_connections = merge ? previous_connections : next_connections;
    auto const link_exit = [&](std::int32_t state, std::int32_t branch) {
        if (merge) {
            link_previous_connection(state, branch);
        } else {
            link_next_connection(state, branch);
        }
    };
    auto const unlink_exit = [&](std::int32_t state) {
        if (merge) {
            unlink_previous_connection(state);
        } else {
            unlink_next_connection(state);
        }
    };
    if (exit_connections.front().track == nullptr) {
        unlink_exit(0);
    } else {
        build_exit_branch(first_connection_index, points[1], points[6], geometry.direction_b, geometry.first_slope);
        link_exit(0, first_connection_index);
    }
    if (exit_connections[1].track != nullptr) {
        build_exit_branch(second_connection_index, points[2], points[7], geometry.direction_a, geometry.second_slope);
        link_exit(1, second_connection_index);
    } else {
        unlink_exit(1);
    }
    auto const entry = entry_state();
    state = entry;
    applied_state = -1;
    target_state = entry;
    position = static_cast<float>(entry);
    eased_position = static_cast<float>(entry);
    apply_state();
    update_branch_hosted_objects();
    update_sound_positions(true);
}

namespace {
constexpr std::size_t SECTION_SOUND_POSITION_COUNT = 3;
}

void NLSpecialTrack::update_branch_device_sound_positions() {
    for (auto const& branch : branch_tracks) {
        auto& section = branch->segment_section_part().section;
        if (!section.devices_prepared) {
            continue;
        }
        std::array<engine::Vector3<float>, SECTION_SOUND_POSITION_COUNT> positions;
        section.sample_positions(SECTION_SOUND_POSITION_COUNT, positions.data());
        if (section.brake != nullptr) {
            section.brake->set_sound_positions(SECTION_SOUND_POSITION_COUNT, positions.data());
        }
        if (section.transport != nullptr) {
            section.transport->set_sound_positions(SECTION_SOUND_POSITION_COUNT, positions.data());
        }
    }
}

void NLSpecialTrack::update_sound_positions(bool forced) {
    if (!forced) {
        return;
    }
    update_branch_device_sound_positions();
}

SwitchTrackSpecialTrack const* NLSpecialTrack::as_switch_track() const {
    return nullptr;
}

SwitchTrackSpecialTrack const* NLSpecialTrack::swing_catwalk_switch() const {
    if (owner_coaster == nullptr || !owner_coaster->style->track_style->special_tracks.swing_switch_catwalk) {
        return nullptr;
    }
    auto const* const switch_track = as_switch_track();
    if (switch_track == nullptr || switch_track->mirrored != SwitchTrackSides::left_and_right || switch_track->motion != SwitchMotion::swing) {
        return nullptr;
    }
    return switch_track;
}

SwitchTrackMergeSpecialTrack const* NLSpecialTrack::as_merge_special_track() const {
    return nullptr;
}

SwitchTrackForkSpecialTrack const* NLSpecialTrack::as_fork_special_track() const {
    return nullptr;
}

TransferTableSpecialTrack const* NLSpecialTrack::as_transfer_table_special_track() const {
    return nullptr;
}

char const* NLSpecialTrack::first_state_label() const {
    return "LEFT";
}

char const* NLSpecialTrack::second_state_label() const {
    return "RIGHT";
}

void NLSpecialTrack::release_device_sounds_and_unlock() {
    resets_blocks = false;
    device->release_sounds();
}

void NLSpecialTrack::build_branch_objects(engine::JobState*, PathTable*, CoasterIntern*) {}

bool NLSpecialTrack::is_selectable() const {
    if (state_one_selected) {
        return true;
    }
    return state_zero_selected;
}

std::int32_t NLSpecialTrack::switch_to(std::int32_t direction) {
    if (state == direction) {
        return 1;
    }
    if (!is_selectable() || direction < 0) {
        return 0;
    }
    if (direction >= state_count()) {
        return 0;
    }
    set_state(direction, false);
    return 1;
}

bool NLSpecialTrack::is_branch_track(std::int32_t branch, Track const* track) const {
    return branch != -1 && branch_tracks[branch].get() == track->base_track;
}

void NLSpecialTrack::release_sounds() {
    release_device_sounds_and_unlock();
}

void NLSpecialTrack::request_manual_switch(ManualSwitchRequest request) {
    auto const first_count = state_count();
    auto const current_state = target_state;
    std::int32_t wanted_state = 0;
    if (request == ManualSwitchRequest::previous_state) {
        if (!state_one_selected) {
            return;
        }
        wanted_state = (current_state > 1 ? current_state : 1) - 1;
    } else if (request == ManualSwitchRequest::next_state) {
        if (!state_zero_selected) {
            return;
        }
        wanted_state = current_state + 1 >= first_count ? first_count - 1 : current_state + 1;
    } else {
        return;
    }
    if (wanted_state == current_state) {
        return;
    }
    auto const checked_count = state_count();
    ASSERT(checked_count >= 0);
    auto const last_state = checked_count - 1;
    auto const limited = wanted_state < last_state ? wanted_state : last_state;
    auto const clamped = wanted_state > 0 ? limited : 0;
    if (clamped == target_state) {
        return;
    }
    target_state = clamped;
    state = -1;
    apply_state();
}

void NLSpecialTrack::initialize_state(engine::JobState* job) {
    can_manual_switch_direction = true;
    resets_blocks = true;
    auto const entry = entry_state();
    auto const count = state_count();
    ASSERT(count >= 0);
    auto const last_state = count - 1;
    auto const limited = entry < last_state ? entry : last_state;
    auto const initial_state = entry > 0 ? limited : 0;
    auto const previous_state = state;
    state = initial_state;
    auto changed = initial_state != previous_state;
    if (initial_state != target_state) {
        target_state = initial_state;
        changed = true;
    }
    auto const value = static_cast<float>(initial_state);
    if (position != value) {
        position = value;
        changed = true;
        if (eased_position != value) {
            eased_position = value;
        }
    } else if (eased_position != value) {
        eased_position = value;
        changed = true;
    }
    if (changed) {
        apply_state();
        update_branch_hosted_objects();
        update_sound_positions(true);
        update_selection();
    }
    engine::Vector3<float> const sound_position{
        .x = static_cast<float>(placement_position.x), .y = static_cast<float>(placement_position.y), .z = static_cast<float>(placement_position.z)};
    device->create_sounds(job, sound_position);
}

void NLSpecialTrack::set_state(std::int32_t new_state, bool immediately) {
    auto const count = state_count();
    ASSERT(count >= 0);
    auto const limited = new_state < count - 1 ? new_state : count - 1;
    auto const clamped = new_state > 0 ? limited : 0;
    if (!immediately) {
        if (clamped == target_state) {
            return;
        }
        target_state = clamped;
        state = -1;
        apply_state();
        return;
    }
    auto const previous_state = state;
    if (clamped != previous_state) {
        state = clamped;
    }
    auto changed = clamped != previous_state;
    if (clamped != target_state) {
        target_state = clamped;
        changed = true;
    }
    auto const value = static_cast<float>(clamped);
    auto const position_unchanged = position == value;
    if (!position_unchanged) {
        position = value;
    }
    if (eased_position != value) {
        eased_position = value;
    } else if (position_unchanged && !changed) {
        return;
    }
    apply_state();
    update_branch_hosted_objects();
    update_sound_positions(true);
}

engine::Matrix4x3rm<double> NLSpecialTrack::connection_frame(std::vector<SpecialTrackConnection> const& connections, std::int32_t index) const {
    engine::Matrix4x3rm<double> result;
    write_connection_frame(connections, index, result);
    return result;
}

void NLSpecialTrack::write_connection_frame(std::vector<SpecialTrackConnection> const& connections, std::int32_t index,
                                         engine::Matrix4x3rm<double>& out) const {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT_VECTOR_INDEX(position, connections.size());
    out = frame;
    out *= connections[position].frame;
    engine::Vector2<double> heartline_offset = {};
    if (owner_coaster != nullptr) {
        heartline_offset = owner_coaster->heartline_offset(owner_coaster->style.get());
    }
    out.translate_locally_xy(heartline_offset.x, heartline_offset.y);
}

void NLSpecialTrack::next_connection_frame(std::int32_t index, engine::Matrix4x3rm<double>& out) const {
    write_connection_frame(next_connections, index, out);
}

void NLSpecialTrack::previous_connection_frame(std::int32_t index, engine::Matrix4x3rm<double>& out) const {
    write_connection_frame(previous_connections, index, out);
}

engine::Vector3<double> NLSpecialTrack::previous_connection_position(std::int32_t index) const {
    engine::Matrix4x3rm<double> frame;
    write_connection_frame(previous_connections, index, frame);
    return frame.translation();
}

engine::Vector3<double> NLSpecialTrack::next_connection_position(std::int32_t index) const {
    engine::Matrix4x3rm<double> frame;
    write_connection_frame(next_connections, index, frame);
    return frame.translation();
}

void NLSpecialTrack::detach_branch_sections() {
    for (auto const& branch : branch_tracks) {
        auto& part = branch->segment_section_part();
        part.section.clear();
        part.section.release_devices();
        part.segment.clear();
    }
}

void NLSpecialTrack::reset_for_edit() {
    auto const entry = entry_state();
    auto const state_count = this->state_count();
    ASSERT(state_count >= 0);
    auto const last_state = state_count - 1;
    auto const limited = entry < last_state ? entry : last_state;
    auto const initial_state = entry > 0 ? limited : 0;
    auto changed = initial_state != state;
    state = initial_state;
    if (initial_state != target_state) {
        target_state = initial_state;
        changed = true;
    }
    auto const value = static_cast<float>(initial_state);
    if (position != value) {
        position = value;
        changed = true;
    }
    if (eased_position != value) {
        eased_position = value;
        changed = true;
    }
    if (!changed) {
        return;
    }
    apply_state();
    update_branch_hosted_objects();
    update_sound_positions(true);
}

namespace {
constexpr std::uint64_t NEXT_STATE_PICK_INDEX = 0xf;

constexpr std::uint64_t PREVIOUS_STATE_PICK_INDEX = 0x10;

constexpr std::uint32_t special_track_state_changes = 0x2400;
}

void NLSpecialTrack::update_placement() {
    engine::Vector3<double> const unit_scale{.x = 1.0, .y = 1.0, .z = 1.0};
    engine::Matrix4x3rm<double> composed;
    compose_transform_frame(placement_rotation, placement_position, unit_scale, composed);
    placement_frame = composed;
    engine::Vector2<double> heartline_offset = {};
    if (owner_coaster != nullptr) {
        heartline_offset = owner_coaster->heartline_offset(owner_coaster->style.get());
    }
    frame = placement_frame;
    frame.translate_locally_xy(-heartline_offset.x, -heartline_offset.y);
    update_branch_hosted_objects();
}

void NLSpecialTrack::step_state_for_pick(std::uint64_t pick_index) {
    auto const count = state_count();
    auto const current = state;
    std::int32_t requested = 0;
    if (pick_index == PREVIOUS_STATE_PICK_INDEX) {
        auto const base = current < 1 ? count : current;
        requested = base - 1;
    } else if (pick_index == NEXT_STATE_PICK_INDEX) {
        requested = current + 1 >= count ? 0 : current + 1;
    } else {
        return;
    }
    if (requested == current) {
        return;
    }
    if (owner_coaster == nullptr) {
        return;
    }
    auto const checked_count = state_count();
    ASSERT(checked_count >= 0);
    auto const upper_limited = requested < checked_count - 1 ? requested : checked_count - 1;
    auto const limited = requested > 0 ? upper_limited : 0;
    auto const previous_state = state;
    if (limited != previous_state) {
        state = limited;
    }
    auto changed = limited != previous_state;
    if (limited != target_state) {
        target_state = limited;
        changed = true;
    }
    auto const limited_position = static_cast<float>(limited);
    auto applies = changed;
    if (position != limited_position) {
        position = limited_position;
        if (eased_position != limited_position) {
            eased_position = limited_position;
        }
        applies = true;
    } else if (eased_position != limited_position) {
        eased_position = limited_position;
        applies = true;
    }
    if (applies) {
        apply_state();
        update_branch_hosted_objects();
        this->update_sound_positions(true);
    }
    owner_coaster->add_changes(special_track_state_changes);
    owner_coaster->rebuild(nullptr);
    auto* const editor = editor_instance.get();
    if (editor != nullptr) {
        editor->refresh_first_pending = true;
        editor->refresh_panels();
    }
}

void NLSpecialTrack::place_hosted_object(engine::GameObject* object, engine::Matrix4x3rm<float> const& object_frame) {
    static_cast<engine::MovingObject*>(object)->set_local_frame(&object_frame);
    object->update_hierarchy(true, false, 0);
    hosted_objects.push_back(engine::IntrusivePointer<engine::GameObject>::retained(object));
    object->add_to_octree();
}

void NLSpecialTrack::compute_branch_step_point_positions() {
    for (auto const& branch_track : branch_tracks) {
        branch_track->compute_step_point_positions();
    }
}

void NLSpecialTrack::compute_branch_cumulative_arc_lengths() {
    for (auto const& branch_track : branch_tracks) {
        branch_track->compute_cumulative_arc_length();
    }
}

void NLSpecialTrack::compute_branch_parallel_transports() {
    for (auto const& branch_track : branch_tracks) {
        branch_track->compute_parallel_transport();
    }
}

void NLSpecialTrack::build_branch_rolls() {
    for (auto const& branch_track : branch_tracks) {
        branch_track->build_roll();
    }
}

void NLSpecialTrack::build_branch_traces(engine::Vector2<double> const& heartline_offset, engine::Vector2<double> const& third_trace_offset,
                                         engine::Vector2<double> const& fourth_trace_offset) {
    for (auto const& branch_track : branch_tracks) {
        branch_track->build_traces(heartline_offset, third_trace_offset, fourth_trace_offset);
    }
}

namespace {
constexpr std::int64_t BRANCH_INDEX_BASE = 0x11;
}

void NLSpecialTrack::build_branch_sections() {
    auto const branch_count = static_cast<std::uint64_t>(branch_tracks.size());
    if (branch_count != 0) {
        auto const branch_total = std::max<std::uint64_t>(branch_count, 1);
        for (std::uint64_t index = 0; index != branch_total; ++index) {
            auto* const owner = pick_object->special_track;
            auto const previous_count = static_cast<std::int32_t>(owner->previous_connections.size());
            auto const next_count = static_cast<std::int32_t>(owner->next_connections.size());
            auto const base_index = static_cast<std::int64_t>(index) + previous_count + next_count + BRANCH_INDEX_BASE;
            branch_tracks[index]->build_sections(base_index);
        }
    }
    update_branch_hosted_objects();
}

bool NLSpecialTrack::any_branch_segment_tunneled() const {
    auto const count = static_cast<std::int32_t>(branch_tracks.size());
    for (std::int64_t index = 0; index < count; ++index) {
        ASSERT(static_cast<std::size_t>(index) != branch_tracks.size());
        for (auto* const segment : branch_tracks[index]->segmentation.segments) {
            if (segment->settings.tunnel != TunnelType::none) {
                return true;
            }
        }
    }
    return false;
}
}
