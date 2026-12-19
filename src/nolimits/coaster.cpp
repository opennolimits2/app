#include "nolimits/coaster.hpp"

#include "engine/allege.hpp"
#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/engine.hpp"
#include "engine/entity.hpp"
#include "engine/file.hpp"
#include "engine/game_object.hpp"
#include "engine/gui/gui.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/log_function.hpp"
#include "engine/matrix.hpp"
#include "engine/moving_camera_object.hpp"
#include "engine/nlvm/vm_state.hpp"
#include "engine/node_runtime_cache_node.hpp"
#include "engine/ref_object.hpp"
#include "engine/scalar_math.hpp"
#include "engine/spline.hpp"
#include "engine/stereo_view_setup.hpp"
#include "engine/string_tools.hpp"
#include "engine/text_format.hpp"
#include "engine/vector.hpp"
#include "nolimits/acceleration_extents_consumer.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/block_order_less.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/blocks_tube_spline_color_generator.hpp"
#include "nolimits/bogie_sample.hpp"
#include "nolimits/brake_block_node.hpp"
#include "nolimits/branch_track.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster_comb_spline_box_generator.hpp"
#include "nolimits/coaster_comb_spline_max_time.hpp"
#include "nolimits/coaster_commands.hpp"
#include "nolimits/coaster_edit_handles.hpp"
#include "nolimits/coaster_g_force_spline_data_converter.hpp"
#include "nolimits/coaster_intern.hpp"
#include "nolimits/coaster_properties_dialog_data.hpp"
#include "nolimits/coaster_radius_comb_spline_generator.hpp"
#include "nolimits/coaster_radius_spline_data_converter.hpp"
#include "nolimits/coaster_speed_spline_data_converter.hpp"
#include "nolimits/coaster_spline_data_converter.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/coaster_time_comb_spline_data_converter.hpp"
#include "nolimits/coaster_time_comb_spline_generator.hpp"
#include "nolimits/command.hpp"
#include "nolimits/commands/compute_restrictions_command.hpp"
#include "nolimits/curvature_sample_producer.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/dummy_lighting_tube_spline_color_generator.hpp"
#include "nolimits/edit_object.hpp"
#include "nolimits/edit_object_group.hpp"
#include "nolimits/edit_object_matrix_stack.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/editor_gizmo_library.hpp"
#include "nolimits/editor_handle_meshes.hpp"
#include "nolimits/editor_menu.hpp"
#include "nolimits/editor_ring_strip.hpp"
#include "nolimits/editor_track_panels.hpp"
#include "nolimits/element.hpp"
#include "nolimits/element_vertex.hpp"
#include "nolimits/entity_name_paths.hpp"
#include "nolimits/final_render_model_loading.hpp"
#include "nolimits/gear.hpp"
#include "nolimits/lift_block_node.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/maximum_speed_consumer.hpp"
#include "nolimits/message_log.hpp"
#include "nolimits/nativemethods/native_methods.hpp"
#include "nolimits/no_block_block_node.hpp"
#include "nolimits/offline_block_node.hpp"
#include "nolimits/option_names.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/park_write_chunks.hpp"
#include "nolimits/paths.hpp"
#include "nolimits/pick_object.hpp"
#include "nolimits/play_frame.hpp"
#include "nolimits/play_lifecycle.hpp"
#include "nolimits/play_view.hpp"
#include "nolimits/query_selected_support_pick_object_iterator.hpp"
#include "nolimits/ref_object_list.hpp"
#include "nolimits/ride.hpp"
#include "nolimits/roll_point.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/script_runner.hpp"
#include "nolimits/scripted_brake_block_node.hpp"
#include "nolimits/scripted_lift_block_node.hpp"
#include "nolimits/scripted_station_block_node.hpp"
#include "nolimits/scripted_storage_block_node.hpp"
#include "nolimits/scripted_transport_block_node.hpp"
#include "nolimits/section.hpp"
#include "nolimits/section_dialog_names.hpp"
#include "nolimits/section_separator_point.hpp"
#include "nolimits/segment_mesh.hpp"
#include "nolimits/segment_section_part.hpp"
#include "nolimits/selectable_support_component.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/shuttle_station_block_node.hpp"
#include "nolimits/shuttle_storage_block_node.hpp"
#include "nolimits/single_pick_index_pick_object.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_connection.hpp"
#include "nolimits/speed_sample_producer.hpp"
#include "nolimits/station_block_node.hpp"
#include "nolimits/storage_block_node.hpp"
#include "nolimits/structure_frame.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/support_template.hpp"
#include "nolimits/support_track_point.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/switch_track_fork_special_track.hpp"
#include "nolimits/switch_track_merge_special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_attachment.hpp"
#include "nolimits/track_distance.hpp"
#include "nolimits/track_end_extents.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_position.hpp"
#include "nolimits/track_range.hpp"
#include "nolimits/track_sample_consumer.hpp"
#include "nolimits/track_sample_visitors.hpp"
#include "nolimits/track_segment_build.hpp"
#include "nolimits/track_segmentation.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/track_tools.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_trigger_listener.hpp"
#include "nolimits/track_vertex.hpp"
#include "nolimits/train.hpp"
#include "nolimits/train_setup.hpp"
#include "nolimits/train_slot.hpp"
#include "nolimits/transfer_table_special_track.hpp"
#include "nolimits/tube_spline_color_generator.hpp"
#include "nolimits/tunnel_convex_intersector.hpp"
#include "nolimits/unit_system.hpp"
#include "nolimits/unit_system_calls.hpp"
#include "nolimits/various_types.hpp"
#include "nolimits/virtual_machine_environment.hpp"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <new>
#include <numbers>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace nolimits {

bool NLCoaster::track_ranges_between(NLTrackPos const& from, NLTrackPos const& to, bool clear_ranges, TrackRanges& ranges) const {
    if (clear_ranges) {
        ranges.clear();
    }
    if (from == to) {
        return true;
    }
    auto passed_start_track = false;
    auto position = from;
    auto const* start_track = position.track.base_track;
    while (true) {
        if (position.track.base_track == to.track.base_track && !(position.step_coord.value > to.step_coord.value)) {
            ASSERT(position.step_coord.value < to.step_coord.value);
            ASSERT(to.step_coord.value >= position.step_coord.value);
            if (position.track.is_closed_circuit()) {
                auto to_step_coord = to.step_coord.value;
                if (to_step_coord == position.track.upper_step_coord().value) {
                    add_track_range(ranges, {.range_start = position.step_coord, .range_end = {}, .track = position.track, .range_over_end = true});
                    return true;
                }
            }
            add_track_range(ranges, {.range_start = position.step_coord, .range_end = to.step_coord, .track = position.track, .range_over_end = false});
            return true;
        }
        if (position.track.base_track == start_track) {
            if (passed_start_track) {
                return false;
            }
            passed_start_track = true;
        }
        ASSERT(position.track.upper_step_coord().value >= position.step_coord.value);
        if (position.track.is_closed_circuit()) {
            add_track_range(ranges, {.range_start = position.step_coord, .range_end = {}, .track = position.track, .range_over_end = true});
        } else {
            auto start = position.step_coord;
            add_track_range(ranges, {.range_start = start, .range_end = position.track.upper_step_coord(), .track = position.track, .range_over_end = false});
        }
        if (position.track.empty()) {
            return false;
        }
        auto* next_track = position.track.base_track->next_base_track();
        if (next_track == nullptr) {
            return false;
        }
        position = {.step_coord = {}, .track = {.base_track = next_track}};
        if (position == to) {
            return true;
        }
    }
}

bool NLCoaster::update_train_ranges(NLTrain& train) const {
    auto half_length = train.half_length;
    NLTrackPos position;
    train.occupied_ranges.clear();
    position = train.position;
    if (!move_position(half_length, position, TrackTrace::backbone, false, &train.occupied_ranges)) {
        return false;
    }
    position = train.position;
    if (!move_position(-half_length, position, TrackTrace::backbone, false, &train.occupied_ranges)) {
        return false;
    }
    train.span_ranges.clear();
    train.leading_end = train.position;
    if (auto leading_length = train.leading_length(); leading_length > 0) {
        move_position(leading_length, train.leading_end, TrackTrace::backbone, false, &train.span_ranges);
    }
    train.trailing_end = train.position;
    if (auto trailing_length = train.trailing_length(); trailing_length > 0) {
        move_position(-trailing_length, train.trailing_end, TrackTrace::backbone, false, &train.span_ranges);
    }
    return true;
}

void NLCoaster::discard_processed_events() {
    auto count = processed_event_count;
    if (count == 0) {
        return;
    }
    processed_event_count = 0;
    auto size = events.size();
    if (count == size) {
        events.clear();
        return;
    }
    if (count > size) {
        return;
    }
    events.erase(events.begin(), events.begin() + count);
}

void NLCoaster::request_advance_forward(std::int32_t station_index) {
    push_event({.source = nullptr, .train = nullptr, .parameter = station_index, .type = CoasterEventType::advance_forward_requested});
}

void NLCoaster::request_advance_backward(std::int32_t station_index) {
    push_event({.source = nullptr, .train = nullptr, .parameter = station_index, .type = CoasterEventType::advance_backward_requested});
}

void NLCoaster::push_event(CoasterEvent const& event) {
    events.push_back(event);
}

void NLCoaster::process_trigger(NLTrackTrigger& trigger, NLTrain& train, NLTrackPos const& position, bool silent) {
    auto const train_bit = 1u << (train.index & 31u);
    trigger.entered_trains &= ~train_bit;
    trigger.left_trains &= ~train_bit;
    auto const inside = track_ranges_contain(train.swept_ranges, position);
    auto const was_inside = (trigger.inside_trains & train_bit) != 0;
    if (inside != was_inside) {
        if (inside) {
            trigger.inside_trains |= train_bit;
            trigger.entered_trains |= train_bit;
            if (!silent) {
                push_event({.source = &trigger, .train = &train, .parameter = 0, .type = CoasterEventType::trigger_entered});
            }
            for (auto* listener : trigger.listeners) {
                listener->train_entered(&trigger, &train);
            }
        } else {
            trigger.inside_trains &= ~train_bit;
            trigger.left_trains |= train_bit;
            if (!silent) {
                push_event({.source = &trigger, .train = &train, .parameter = 0, .type = CoasterEventType::trigger_left});
            }
            for (auto* listener : trigger.listeners) {
                listener->train_left(&trigger, &train);
            }
        }
    }
    auto const gear_count = static_cast<std::int32_t>(train.gears.size());
    for (std::int32_t gear_index = 0; gear_index < gear_count; ++gear_index) {
        auto& gear = *train.gears[gear_index];
        auto const has_rear_bogie = gear.has_rear_bogie;
        auto const bogie_count = static_cast<std::int32_t>(has_rear_bogie) + 1;
        if (!(gear.previous_bogie_positions[0] == position) && track_ranges_contain(gear.bogie_ranges[0], position)) {
            for (auto* listener : trigger.listeners) {
                listener->bogie_passed(&trigger, &train, gear_index, gear_count, 0, bogie_count);
            }
        }
        if (!has_rear_bogie) {
            continue;
        }
        if (gear.previous_bogie_positions[1] == position || !track_ranges_contain(gear.bogie_ranges[1], position)) {
            continue;
        }
        for (auto* listener : trigger.listeners) {
            listener->bogie_passed(&trigger, &train, gear_index, gear_count, 1, bogie_count);
        }
    }
}

Track const& NLCoaster::track_at(std::uint32_t index) const {
    auto const size = tracks.size();
    ASSERT_VECTOR_INDEX(index, size);
    return tracks[index];
}

void NLCoaster::clamp_position_to_tracks(NLTrackPos& position) const {
    auto const count = static_cast<std::int32_t>(tracks.size());
    if (count < 1) {
        position.track = {};
        return;
    }
    for (std::uint32_t index = 0; index != static_cast<std::uint32_t>(count); ++index) {
        if (track_at(index).base_track == position.track.base_track) {
            auto const step_coord = position.step_coord;
            position.step_coord = step_coord.clamped(0.0, position.track.upper_step_coord().value);
            return;
        }
    }
    ASSERT(!tracks.empty());
    auto const first_track = tracks[0];
    ASSERT(first_track.base_track != nullptr);
    position.step_coord = {};
    position.track = first_track;
}

std::int32_t NLCoaster::custom_track_index(CustomTrack const* custom_track) const {
    if (custom_track == nullptr) {
        return -1;
    }
    auto const count = static_cast<std::int32_t>(tracks.size());
    for (std::int32_t index = 0; index < count; ++index) {
        if (track_at(static_cast<std::uint32_t>(index)).custom_track() == custom_track) {
            return index;
        }
    }
    return -1;
}

std::int32_t NLCoaster::branch_track_index(NLSpecialTrack const* special_track, std::int32_t branch) const {
    auto const& branch_tracks = special_track->branch_tracks;
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(branch));
    ASSERT_VECTOR_INDEX(position, branch_tracks.size());
    auto const count = static_cast<std::int32_t>(tracks.size());
    if (count < 1) {
        return -1;
    }
    auto const* branch_track = static_cast<BaseTrack const*>(branch_tracks[position].get());
    for (std::int32_t index = 0; index < count; ++index) {
        if (track_at(static_cast<std::uint32_t>(index)).base_track == branch_track) {
            return index;
        }
    }
    return -1;
}

CustomTrack* NLCoaster::custom_track_at(std::int32_t index) const {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT_VECTOR_INDEX(position, custom_tracks.size());
    return custom_tracks[position].get();
}

NLSpecialTrack* NLCoaster::special_track_at_index(std::int32_t index) const {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT_VECTOR_INDEX(position, special_tracks.size());
    return special_tracks[position].get();
}

void NLCoaster::add_changes(std::uint32_t const& flags) {
    if (!tracks_changes || flags == 0) {
        return;
    }
    changes |= flags;
    if ((changes & ~std::uint32_t{0x2040}) != 0) {
        changes |= 0x2000;
    }
}

void NLCoaster::add_supports_changes() {
    std::uint32_t const supports_changes = 0x4000;
    add_changes(supports_changes);
}

NLTrain const* NLCoaster::train_pointer_at(std::uint32_t index) const {
    auto const size = trains.size();
    ASSERT_VECTOR_INDEX(index, size);
    return trains[index].get();
}

void NLCoaster::set_block_mode(BlockMode mode) {
    if (!running) {
        return;
    }
    if (block_mode == mode) {
        return;
    }
    block_mode = mode;
    if (mode == BlockMode::full_manual) {
        push_event({.type = CoasterEventType::full_manual_block_mode});
    } else if (mode == BlockMode::manual) {
        push_event({.type = CoasterEventType::manual_block_mode});
    } else if (mode == BlockMode::automatic) {
        push_event({.type = CoasterEventType::automatic_block_mode});
    }
    for (auto const& train : trains) {
        train->standstill_time = 0;
    }
    for (auto const& node : block_system->nodes) {
        node->set_mode(mode);
    }
    if (mode != BlockMode::full_manual) {
        return;
    }
    auto const track_count = static_cast<std::int32_t>(tracks.size());
    for (std::int32_t track_index = 0; track_index < track_count; ++track_index) {
        for (auto* section : track_at(static_cast<std::uint32_t>(track_index)).segmentation()->sections) {
            section->apply_transport_settings();
        }
    }
}

void NLCoaster::add_error(char const* message) const {
    message_log_owner->messages.add_error(message);
}

void NLCoaster::add_warning(char const* message) const {
    message_log_owner->messages.add_warning(message);
}

bool NLCoaster::supports_manual_block_mode() const {
    return operating_mode == OperatingMode::standard || operating_mode == OperatingMode::scripted;
}

bool NLCoaster::can_release_emergency_stop(char const** reason) const {
    if (operating_mode != OperatingMode::maintenance_guarded || !emergency_stop || block_mode == BlockMode::full_manual) {
        return true;
    }
    if (reason != nullptr) {
        *reason = "Maintenance Mode needs to be activated before E-Stop can be deactivated.";
    }
    return false;
}

void NLCoaster::set_emergency_stop(bool active) {
    emergency_stop = active;
}

void NLCoaster::notify_switch_changed(bool resets_blocks) {
    if (resets_blocks) {
        block_reset_pending = true;
        return;
    }
    if (!tracks_changes) {
        return;
    }
    changes |= 0x2800u;
}

std::int32_t NLCoaster::nearest_train_index(engine::Vector3<float> const& point, float maximum_distance) const {
    if (trains.empty()) {
        return -1;
    }
    auto nearest_squared_distance = maximum_distance < 1.8446743e19f ? maximum_distance * maximum_distance : FLT_MAX;
    std::int32_t nearest = -1;
    std::int32_t train_index = 0;
    for (auto const& train : trains) {
        if (train->on_track) {
            for (auto const& car : train->cars) {
                auto const& frame = car->frame;
                auto const x = static_cast<float>(frame.rows[0][3]) - point.x;
                auto const y = static_cast<float>(frame.rows[1][3]) - point.y;
                auto const z = static_cast<float>(frame.rows[2][3]) - point.z;
                auto const squared_distance = x * x + y * y + z * z;
                if (squared_distance < nearest_squared_distance) {
                    nearest_squared_distance = squared_distance;
                    nearest = train_index;
                }
            }
        }
        ++train_index;
    }
    return nearest;
}

void NLCoaster::update_scene_objects(engine::StereoViewSetup const* camera) const {
    for (auto const& special_track : special_tracks) {
        special_track->update_scene_objects();
    }
    for (auto const& track : tracks) {
        for (auto* section : track.segmentation()->sections) {
            section->update_scene_objects();
        }
    }
    if (trains.empty()) {
        return;
    }
    if (camera == nullptr) {
        for (auto const& train : trains) {
            if (train->on_track) {
                train->update_scene_objects(true);
            }
        }
        return;
    }
    for (auto const& train : trains) {
        if (!train->on_track) {
            continue;
        }
        auto const gear_count = static_cast<std::int32_t>(train->gears.size());
        if (train->velocity == 0 || gear_count == 0) {
            train->update_scene_objects(true);
            continue;
        }
        auto const& frame = train->gears[gear_count / 2]->frame;
        engine::Vector3<float> const center = {
            .x = static_cast<float>(frame.rows[0][3]),
            .y = static_cast<float>(frame.rows[1][3]),
            .z = static_cast<float>(frame.rows[2][3]),
        };
        engine::Vector3<float> local;
        engine::transform_point_matrix4x3rm_dispatched(camera->head_view, center, local);
        auto const half_length = static_cast<float>(train->half_length);
        if (local.z > half_length + 5.0f) {
            train->update_scene_objects(false);
            continue;
        }
        auto const squared_distance = (local.x * local.x + local.y * local.y + local.z * local.z) * camera->zoom;
        auto const visible_radius = 22.0f + half_length;
        train->update_scene_objects(!(squared_distance > visible_radius * visible_radius));
    }
}

bool NLCoaster::view_point_matrix(std::int32_t train_index, std::int32_t car_index, std::int32_t seat_index, engine::Matrix4x3rm<float>* matrix,
                                  engine::Matrix4x3rm<float>* view_frame, engine::Vector3<float>* view_position) const {
    if (train_index < 0 || static_cast<std::size_t>(static_cast<std::uint32_t>(train_index)) >= trains.size() || car_index < 0) {
        return false;
    }
    auto const& train = *trains[static_cast<std::uint32_t>(train_index)];
    if (!train.on_track || train.view_point_roll_thing_count() <= car_index) {
        return false;
    }
    auto const* const roll_thing = train.view_point_roll_thing(car_index);
    if (seat_index < 0) {
        return false;
    }
    auto const& view_points = roll_thing->view_points;
    auto const view_point_count = view_points.size();
    if (static_cast<std::int32_t>(view_point_count) <= seat_index) {
        return false;
    }
    ASSERT_VECTOR_INDEX(static_cast<std::uint32_t>(seat_index), view_point_count);
    auto const& camera = static_cast<engine::MovingCameraObject const&>(*view_points[static_cast<std::uint32_t>(seat_index)]);
    *matrix = camera.local_frame;
    if (auto const* const parent_node = camera.node_cache_node.get(); parent_node != nullptr) {
        *matrix *= parent_node->world;
    }
    *matrix *= camera.camera_matrix;
    matrix->normalize_axes();
    if (view_frame != nullptr) {
        roll_thing->view_frame(*view_frame);
    }
    if (view_position != nullptr) {
        roll_thing->view_position(*view_position);
    }
    return true;
}

bool NLCoaster::frame_at(NLTrackPos const& position, bool reversed, engine::Matrix4x3rm<double>& frame, double* four_dimensional_parameter,
                         float* sky_light_factor) const {
    ASSERT(!step_point_pos_and_length_update_only);
    if (position.track.base_track == nullptr) {
        return false;
    }
    position.track.frame_at(TrackTrace::center, position.step_coord, true, frame);
    if (reversed) {
        frame.rotate_locally_around_y(3.141592653589793);
    }
    if (four_dimensional_parameter != nullptr || sky_light_factor != nullptr) {
        position.track.step_attributes_at(position.step_coord, four_dimensional_parameter, sky_light_factor);
    }
    return true;
}

bool NLCoaster::look_ahead_point(std::int32_t train_index, std::int32_t car_index, float distance, engine::Vector3<float>& point) const {
    if (train_index < 0 || static_cast<std::size_t>(static_cast<std::uint32_t>(train_index)) >= trains.size() || car_index < 0) {
        return false;
    }
    auto const& train = *trains[static_cast<std::uint32_t>(train_index)];
    if (!train.on_track || train.view_point_roll_thing_count() <= car_index) {
        return false;
    }
    auto const* const roll_thing = train.view_point_roll_thing(car_index);
    auto const* const gear = roll_thing->balancing_gear();
    if (gear == nullptr) {
        return false;
    }
    auto position = gear->bogie_positions[0];
    if (position.track.base_track == nullptr) {
        return false;
    }
    ASSERT(!step_point_pos_and_length_update_only);
    engine::Matrix4x3rm<double> frame;
    position.track.frame_at(TrackTrace::center, position.step_coord, true, frame);
    auto const original_frame = frame;
    original_frame.invert_similarity_into(frame);
    auto const local = frame.transform_point({.x = static_cast<double>(point.x), .y = static_cast<double>(point.y), .z = static_cast<double>(point.z)});
    move_position(static_cast<double>(distance), position, TrackTrace::backbone, false, nullptr);
    if (!frame_at(position, false, frame, nullptr, nullptr)) {
        return false;
    }
    auto const world = frame.transform_point(local);
    point = {.x = static_cast<float>(world.x), .y = static_cast<float>(world.y), .z = static_cast<float>(world.z)};
    return true;
}

namespace {
constexpr double FINE_SAMPLING_STEP = 0.1;
}

bool NLCoaster::nearest_track_point(bool cooperative, bool lock_flagged_tracks, engine::Vector3<float> const* position, float maximum_distance,
                                    bool limit_distance, bool coarse_sampling, float* nearest_distance, NLTrackPos* nearest) {
    auto const scaled = static_cast<double>(maximum_distance) * 0.5;
    auto const capped = std::fmin(scaled, 10.0);
    auto const coarse_step = std::max(capped, FINE_SAMPLING_STEP);
    auto const step = coarse_sampling ? coarse_step : FINE_SAMPLING_STEP;
    *nearest_distance = std::numeric_limits<float>::max();
    auto const track_count = static_cast<std::int32_t>(tracks.size());
    if (track_count < 1) {
        return false;
    }
    auto const maximum_squared = maximum_distance * maximum_distance;
    auto const ignore_distance = !limit_distance;
    auto found = false;
    for (std::uint64_t track_position = 0; track_position != static_cast<std::uint32_t>(track_count); ++track_position) {
        ASSERT_VECTOR_INDEX(track_position, tracks.size());
        auto& track = tracks[track_position];
        auto locked = false;
        if (lock_flagged_tracks && track.is_movable_branch() && cooperative) {
            update_mutex.lock();
            locked = true;
        }
        auto const length = track.trace_length(TrackTrace::center);
        auto const segments = segment_count(SegmentRounding::nearest, length, step);
        if (segments >= 0) {
            for (std::int32_t segment = 0; segment != segments + 1; ++segment) {
                auto const distance = segment_boundary_position(segment, segments, length, length, 0.0, length);
                engine::Matrix4x3rm<float> frame;
                track.single_precision_frame_at_distance(TrackTrace::center, distance, true, frame);
                auto const delta_x = frame.rows[0][3] - position->x;
                auto const delta_y = frame.rows[1][3] - position->y;
                auto const delta_z = frame.rows[2][3] - position->z;
                auto const squared_y = delta_y * delta_y;
                auto const planar = delta_x * delta_x + squared_y;
                auto const squared = delta_z * delta_z + planar;
                auto const within = ignore_distance || !(squared > maximum_squared);
                if (!within || !(squared < *nearest_distance)) {
                    continue;
                }
                *nearest_distance = squared;
                if (nearest != nullptr) {
                    auto const coord = track.step_coord_from_distance(TrackTrace::center, distance);
                    ASSERT(!track.empty());
                    nearest->track = track;
                    nearest->step_coord = coord;
                }
                found = true;
            }
        }
        if (locked) {
            update_mutex.unlock();
        }
        if (cooperative) {
            std::this_thread::yield();
        }
    }
    return found;
}

bool NLCoaster::find_sound_environment(std::int32_t zone, engine::Vector3<float> const* position, std::int32_t* index, float* strength) {
    auto const& elements = intern->bounded_elements;
    auto const count = static_cast<std::int32_t>(elements.size());
    for (std::int32_t element_index = 0; element_index < count; ++element_index) {
        auto const* const element = static_cast<TunnelConvexIntersector const*>(elements.at(element_index));
        if (zone != 0 && element->type == TunnelType::virtual_tunnel_without_sound) {
            continue;
        }
        float remaining_distance;
        float distance;
        if (element->contains(*position, distance, remaining_distance)) {
            *index = element->identifier;
            *strength = remaining_distance < distance ? remaining_distance : distance;
            return true;
        }
    }
    *index = -1;
    *strength = 0;
    return false;
}

struct CustomTrackNodes {
    BlockNode* first = nullptr;
    BlockNode* last = nullptr;
};

void NLCoaster::sort_block_entries(std::vector<BlockOrderEntry>& entries) {
    std::ranges::stable_sort(entries, BlockOrderLess{});
}

void NLCoaster::store_ordered_nodes(std::vector<BlockNode*>& target, std::vector<BlockOrderEntry> const& entries) {
    target.clear();
    target.reserve(entries.size());
    for (auto const& entry : entries) {
        target.push_back(entry.node);
    }
}

std::unique_ptr<BlockNode> NLCoaster::create_section_block_node(NLSection* section, CustomTrack* custom_track, bool scripted) {
    switch (section->settings.type) {
    case SectionType::station:
        if (scripted) {
            return std::make_unique<ScriptedStationBlockNode>(section, custom_track, nullptr, this);
        }
        if (section->is_block_capable()) {
            return std::make_unique<StationBlockNode>(section, custom_track, nullptr, this);
        }
        return nullptr;
    case SectionType::storage:
        if (scripted) {
            return std::make_unique<ScriptedStorageBlockNode>(section, custom_track, nullptr, this, true);
        }
        if (section->is_block_capable()) {
            return std::make_unique<StorageBlockNode>(section, custom_track, nullptr, this);
        }
        return nullptr;
    case SectionType::transport:
        if (scripted) {
            return std::make_unique<ScriptedTransportBlockNode>(section, custom_track, nullptr, this, false);
        }
        return nullptr;
    case SectionType::brake:
        if (scripted) {
            auto const has_block = section->is_block_capable();
            return std::make_unique<ScriptedBrakeBlockNode>(section, custom_track, nullptr, this, has_block);
        }
        if (section->is_block_capable()) {
            return std::make_unique<BrakeBlockNode>(section, custom_track, nullptr, this);
        }
        return nullptr;
    case SectionType::lift:
        if (scripted) {
            auto const has_block = section->is_block_capable();
            return std::make_unique<ScriptedLiftBlockNode>(section, custom_track, nullptr, this, has_block);
        }
        if (section->is_block_capable()) {
            return std::make_unique<LiftBlockNode>(section, custom_track, nullptr, this);
        }
        return nullptr;
    case SectionType::track:
        break;
    }
    if (section->is_block_capable()) {
        return std::make_unique<OfflineBlockNode>(section, custom_track, nullptr, this);
    }
    return nullptr;
}

void NLCoaster::connect_next_connections(BlockNode& node, NLSpecialTrack& special_track, std::vector<CustomTrackNodes> const& pairs) {
    auto const count = static_cast<std::int32_t>(special_track.next_connections.size());
    for (std::uint32_t index = 0; index != static_cast<std::uint32_t>(count); ++index) {
        auto const& connections = special_track.next_connections;
        ASSERT_VECTOR_INDEX(index, connections.size());
        auto* const track = connections[index].track;
        if (track == nullptr) {
            node.add_next_node(nullptr);
            continue;
        }
        auto const position = index_of_custom_track(track);
        auto const pair_index = static_cast<std::size_t>(static_cast<std::int64_t>(position));
        ASSERT_VECTOR_INDEX(pair_index, pairs.size());
        auto* const other = pairs[pair_index].first;
        node.add_next_node(other);
        other->add_previous_node(&node);
    }
}

void NLCoaster::connect_previous_connections(BlockNode& node, NLSpecialTrack& special_track, std::vector<CustomTrackNodes> const& pairs) {
    auto const count = static_cast<std::int32_t>(special_track.previous_connections.size());
    for (std::uint32_t index = 0; index != static_cast<std::uint32_t>(count); ++index) {
        auto const& connections = special_track.previous_connections;
        ASSERT_VECTOR_INDEX(index, connections.size());
        auto* const track = connections[index].track;
        if (track == nullptr) {
            node.add_previous_node(nullptr);
            continue;
        }
        auto const position = index_of_custom_track(track);
        auto const pair_index = static_cast<std::size_t>(static_cast<std::int64_t>(position));
        ASSERT_VECTOR_INDEX(pair_index, pairs.size());
        auto* const other = pairs[pair_index].last;
        node.add_previous_node(other);
        other->add_next_node(&node);
    }
}

void NLCoaster::rebuild_block_system() {
    if (block_system != nullptr) {
        block_system->clear();
    } else {
        block_system = std::make_unique<BlockSystem>();
    }
    auto const mode = operating_mode;
    if (mode == OperatingMode::maintenance_guarded) {
        for (auto track_position = custom_tracks.begin(); track_position != custom_tracks.end(); ++track_position) {
            auto* const track = track_position->get();
            auto const section_count = static_cast<std::int32_t>(track->segmentation.sections.size());
            if (section_count < 1) {
                continue;
            }
            for (std::uint32_t index = 0; index != static_cast<std::uint32_t>(section_count); ++index) {
                auto* const section = track->segmentation.sections[index];
                if (section->settings.type == SectionType::storage) {
                    block_system->add_node(std::make_unique<ShuttleStorageBlockNode>(section, track, nullptr, this));
                } else if (section->settings.type == SectionType::station) {
                    block_system->add_node(std::make_unique<ShuttleStationBlockNode>(section, track, nullptr, this));
                }
            }
        }
    } else {
        auto const scripted = mode == OperatingMode::scripted;
        std::vector<CustomTrackNodes> pairs;
        if (custom_tracks.size() != 0) {
            pairs.reserve(custom_tracks.size());
        }
        for (auto track_position = custom_tracks.begin(); track_position != custom_tracks.end(); ++track_position) {
            auto* const track = track_position->get();
            BlockNode* first = nullptr;
            BlockNode* last = nullptr;
            auto const section_count = static_cast<std::int32_t>(track->segmentation.sections.size());
            if (section_count >= 1) {
                for (std::uint32_t index = 0; index != static_cast<std::uint32_t>(section_count); ++index) {
                    auto* const section = track->segmentation.sections[index];
                    auto* const node = block_system->add_node(create_section_block_node(section, track, scripted));
                    if (node == nullptr) {
                        continue;
                    }
                    if (first == nullptr) {
                        first = node;
                    }
                    if (last != nullptr) {
                        last->add_next_node(node);
                        node->add_previous_node(last);
                    }
                    last = node;
                }
            }
            if (track->closed_circuit != 0 && first != nullptr && last != nullptr) {
                first->add_previous_node(last);
                last->add_next_node(first);
            } else if (first == nullptr && last == nullptr) {
                auto* const node = block_system->add_node(std::make_unique<NoBlockBlockNode>(nullptr, track, nullptr, this));
                first = node;
                last = node;
            }
            pairs.push_back({.first = first, .last = last});
        }
        ASSERT(pairs.size() == custom_tracks.size());
        for (auto special_position = special_tracks.begin(); special_position != special_tracks.end(); ++special_position) {
            auto* const special_track = special_position->get();
            auto* const node = block_system->add_node(special_track->block_node(scripted));
            if (node == nullptr) {
                continue;
            }
            connect_next_connections(*node, *special_track, pairs);
            connect_previous_connections(*node, *special_track, pairs);
        }
    }
    auto const track_count = static_cast<std::int32_t>(tracks.size());
    for (std::uint32_t index = 0; index != static_cast<std::uint32_t>(track_count); ++index) {
        ASSERT_VECTOR_INDEX(index, tracks.size());
        auto* const segmentation = tracks[index].segmentation();
        auto const section_count = static_cast<std::int32_t>(segmentation->sections.size());
        if (section_count < 1) {
            continue;
        }
        for (std::uint32_t section_index = 0; section_index != static_cast<std::uint32_t>(section_count); ++section_index) {
            block_system->register_section(segmentation->sections[section_index]);
        }
    }
    block_nodes.clear();
    std::vector<BlockOrderEntry> entries;
    auto const node_count = block_system->nodes.size();
    if (static_cast<std::uint32_t>(node_count) != 0) {
        entries.reserve(static_cast<std::size_t>(static_cast<std::int32_t>(node_count)));
    }
    if (static_cast<std::int32_t>(node_count) > 0) {
        for (std::uint32_t index = 0; index != static_cast<std::uint32_t>(node_count); ++index) {
            auto const& nodes = block_system->nodes;
            ASSERT_VECTOR_INDEX(index, nodes.size());
            auto* const node = nodes[index].get();
            if (!node->has_block) {
                continue;
            }
            ASSERT(node->section != nullptr);
            entries.push_back({.node = node, .order = 0});
        }
    }
    auto const entry_count = entries.size();
    for (auto& entry : entries) {
        block_nodes.clear();
        entry.order = entry.node->station_order(block_nodes, static_cast<std::int32_t>(entry_count), false);
    }
    sort_block_entries(entries);
    store_ordered_nodes(block_nodes, entries);
    start_block_nodes.clear();
    entries.clear();
    for (auto const& node : block_system->nodes) {
        if (!node->has_block) {
            continue;
        }
        ASSERT(node->section != nullptr);
        entries.push_back({.node = node.get(), .order = 0});
        entries.back().order = node->station_order(start_block_nodes, static_cast<std::int32_t>(entry_count), true);
    }
    sort_block_entries(entries);
    store_ordered_nodes(start_block_nodes, entries);
    auto const first_train_length = trains.empty() ? 0.0 : trains[0]->length;
    if (block_system != nullptr) {
        for (auto const& node : block_system->nodes) {
            node->reset_ranges(first_train_length);
        }
        for (auto const& node : block_system->nodes) {
            node->clear_block_extension();
        }
    }
    for (auto* const node : block_nodes) {
        node->propagate_block_extension();
    }
}

bool NLCoaster::move_position(double distance, NLTrackPos& position, TrackTrace trace_index, bool clear_ranges, TrackRanges* ranges) const {
    if (ranges != nullptr && clear_ranges) {
        ranges->clear();
    }
    if (position.track.empty()) {
        position.track = {};
        return false;
    }
    auto track = position.track;
    auto const current_distance = track.trace_distance(trace_index, position.step_coord);
    auto target = current_distance + distance;
    if (target == current_distance) {
        return true;
    }
    auto const track_count = static_cast<std::uint32_t>(tracks.size());
    auto const original_track = position.track;
    auto const original_coord = position.step_coord.value;
    Track range_track = ranges != nullptr ? position.track : Track{};
    auto add_range = [&](double start, double end, bool over_end) {
        add_track_range(*ranges, {.range_start = {start}, .range_end = {end}, .track = range_track, .range_over_end = over_end});
    };
    auto place_at = [&](double placed_distance) {
        position.step_coord = track.step_coord_from_distance(trace_index, placed_distance);
        return position.step_coord.value;
    };
    auto range_start = original_coord;
    auto succeeded = true;
    auto crossed_tracks = false;
    auto length = track.trace_length(trace_index);
    if (!(target <= length)) {
        auto const first_length = length;
        auto const first_next = Track{.base_track = position.track.base_track->next_base_track()};
        if (first_next.empty()) {
            succeeded = false;
            target = first_length;
        } else {
            position.track = first_next;
            if (ranges != nullptr) {
                auto const upper = track.upper_step_coord().value;
                ASSERT(upper >= original_coord);
                add_range(original_coord, upper, false);
                range_track = first_next;
            }
            track = first_next;
            length = track.trace_length(trace_index);
            std::uint32_t empty_streak = length <= 0 ? 1 : 0;
            if (empty_streak == track_count) {
                place_at(0);
                return false;
            }
            auto current_length = length;
            target = target - first_length;
            range_start = 0;
            crossed_tracks = true;
            if (!(target <= current_length)) {
                for (;;) {
                    auto const next = Track{.base_track = position.track.base_track->next_base_track()};
                    if (next.empty()) {
                        succeeded = false;
                        target = current_length;
                        break;
                    }
                    position.track = next;
                    if (ranges != nullptr) {
                        auto const upper = track.upper_step_coord().value;
                        ASSERT(upper >= 0);
                        add_range(0, upper, false);
                        range_track = next;
                    }
                    track = next;
                    length = track.trace_length(trace_index);
                    empty_streak = length > 0 ? 0 : empty_streak + 1;
                    if (empty_streak == track_count) {
                        place_at(0);
                        return false;
                    }
                    target = target - current_length;
                    current_length = length;
                    if (!(target > current_length)) {
                        break;
                    }
                }
            }
        }
    }
    auto kept_on_original_track = [&](double coord) {
        ASSERT(position.track.base_track == original_track.base_track);
        auto const moved_against_distance = distance >= 0 ? coord < original_coord : coord > original_coord;
        if (!moved_against_distance) {
            return coord;
        }
        position.step_coord = {original_coord};
        return original_coord;
    };
    auto final_coord = 0.0;
    if (!(target < 0)) {
        auto const coord = place_at(target);
        final_coord = crossed_tracks ? coord : kept_on_original_track(coord);
    } else {
        auto stepped_back = false;
        std::uint32_t empty_streak = 0;
        for (;;) {
            auto const previous = Track{.base_track = position.track.base_track->previous_base_track()};
            if (previous.empty()) {
                auto const coord = place_at(0);
                succeeded = false;
                final_coord = stepped_back || crossed_tracks ? coord : kept_on_original_track(coord);
                break;
            }
            track = previous;
            length = track.trace_length(trace_index);
            ASSERT(!track.empty());
            position.track = track;
            auto upper = 0.0;
            if (ranges != nullptr) {
                ASSERT(range_start >= 0);
                add_range(0, range_start, false);
                upper = previous.upper_step_coord().value;
                range_track = previous;
            }
            empty_streak = stepped_back ? (length > 0 ? 0 : empty_streak + 1) : (length <= 0 ? 1 : 0);
            if (empty_streak == track_count) {
                place_at(0);
                return false;
            }
            if (ranges != nullptr) {
                range_start = upper;
            }
            target = target + length;
            stepped_back = true;
            if (!(target < 0)) {
                final_coord = place_at(target);
                break;
            }
        }
    }
    if (ranges == nullptr) {
        return succeeded;
    }
    auto const final_before_start = final_coord < range_start;
    auto const lower = final_before_start ? final_coord : range_start;
    auto const upper = final_before_start ? range_start : final_coord;
    ASSERT(upper >= lower);
    add_range(lower, upper, false);
    return succeeded;
}

bool NLCoaster::place_cars(NLTrain const& train, bool placement_only) const {
    if (train.position.track.empty()) {
        return false;
    }
    auto all_placed = true;
    for (auto const& gear_pointer : train.gears) {
        auto& gear = *gear_pointer;
        auto const rear_bogie = gear.has_rear_bogie;
        if (train.step_distance == 0 && !placement_only) {
            gear.previous_bogie_positions[0].track = {};
            gear.bogie_ranges[0].clear();
            if (rear_bogie) {
                gear.previous_bogie_positions[1].track = {};
                gear.bogie_ranges[1].clear();
            }
            continue;
        }
        auto front_distance = gear.train_point_offset + gear.half_bogie_spacing;
        auto rear_distance = gear.train_point_offset - gear.half_bogie_spacing;
        if (train.reversed) {
            front_distance = -front_distance;
            rear_distance = -rear_distance;
        }
        auto place_bogie = [&](std::size_t bogie, double bogie_distance) {
            auto& position = gear.bogie_positions[bogie];
            auto const previous_position = position;
            position = train.position;
            if (!move_position(bogie_distance, position, TrackTrace::backbone, false, nullptr)) {
                all_placed = false;
                position.track = {};
                gear.previous_bogie_positions[bogie].track = {};
                gear.bogie_ranges[bogie].clear();
                return;
            }
            if (placement_only) {
                gear.previous_bogie_positions[bogie].track = {};
                gear.bogie_ranges[bogie].clear();
                return;
            }
            auto& range_end = gear.previous_bogie_positions[bogie];
            auto collected = false;
            if (train.step_distance >= 0) {
                range_end = position;
                collected = track_ranges_between(previous_position, range_end, true, gear.bogie_ranges[bogie]);
            } else {
                range_end = previous_position;
                collected = track_ranges_between(position, range_end, true, gear.bogie_ranges[bogie]);
            }
            if (!collected) {
                all_placed = false;
            }
        };
        place_bogie(0, front_distance);
        if (rear_bogie) {
            place_bogie(1, rear_distance);
        }
    }
    return all_placed;
}

void NLCoaster::update_car_frames(NLTrain const& train) const {
    if (train.gears.begin() != train.gears.end()) {
        auto const& coaster_style = *style;
        auto const four_dimensional = coaster_style.four_dimensional;
        auto const evaluate_bogie = [&](NLTrackPos const& position, engine::Matrix4x3rm<double>& frame, double& four_dimensional_parameter,
                                        float& sky_light_factor) {
            if (position.track.empty()) {
                four_dimensional_parameter = 0;
                sky_light_factor = 1;
                frame = engine::Matrix4x3rm<double>::identity();
                return false;
            }
            ASSERT(!step_point_pos_and_length_update_only);
            auto const reversed = train.reversed;
            position.track.frame_at(TrackTrace::center, position.step_coord, true, frame);
            if (reversed) {
                frame.rotate_locally_around_y(std::numbers::pi);
            }
            position.track.step_attributes_at(position.step_coord, four_dimensional ? &four_dimensional_parameter : nullptr, &sky_light_factor);
            if (four_dimensional) {
                four_dimensional_parameter = coaster_style.limit_four_dimensional_parameter(four_dimensional_parameter, four_dimensional_center);
            }
            return true;
        };
        for (auto const& gear_pointer : train.gears) {
            auto& gear = *gear_pointer;
            auto const rear_bogie = gear.has_rear_bogie;
            std::array<engine::Matrix4x3rm<double>, 2> frames;
            std::array<double, 2> four_dimensional_parameters = {};
            std::array<float, 2> sky_light_factors = {1, 1};
            auto all_bogies_on_track = evaluate_bogie(gear.bogie_positions[0], frames[0], four_dimensional_parameters[0], sky_light_factors[0]);
            if (rear_bogie &&
                !evaluate_bogie(gear.bogie_positions[1], frames[1], four_dimensional_parameters[1], sky_light_factors[1])) {
                all_bogies_on_track = false;
            }
            auto const averaged_sky_light_factor = (sky_light_factors[0] + sky_light_factors[1]) * 0.5f;
            gear.set_sky_light_factor(rear_bogie ? averaged_sky_light_factor : sky_light_factors[0]);
            gear.set_bogie_frames(frames);
            if (four_dimensional) {
                gear.set_bogie_four_dimensional_parameters(four_dimensional_parameters);
            }
            gear.set_on_track(all_bogies_on_track);
        }
    }
    for (auto const& car : train.cars) {
        car->update_frame();
    }
    for (auto const& car : train.cars) {
        car->update_after_frames();
    }
    for (auto const& gear : train.gears) {
        gear->apply_pose_if_changed();
    }
    for (auto const& car : train.cars) {
        car->apply_pose_if_changed();
    }
}

bool NLCoaster::can_set_full_manual_mode(std::string* reason, bool allow_current_mode) const {
    if (!running) {
        return engine::fail_with(reason, "Coaster needs to be reset");
    }
    if (paused) {
        return engine::fail_with(reason, "Pause is activated");
    }
    if (!allow_current_mode && block_mode == BlockMode::full_manual) {
        return engine::fail_with(reason, "Coaster is already in Full Manual Mode");
    }
    if ((operating_mode == OperatingMode::standard || operating_mode == OperatingMode::scripted) && !emergency_stop &&
        block_mode != BlockMode::manual) {
        return engine::fail_with(reason, "Coaster must be in Manual Block Mode");
    }
    for (auto const& train : trains) {
        if (train->on_track != 0 && train->standstill_time < 1.0) {
            return engine::fail_with(reason, "All trains need to stop");
        }
    }
    return true;
}

bool NLCoaster::can_set_block_mode(std::string* reason, bool semi_manual, bool allow_current_mode) const {
    if (!running) {
        return engine::fail_with(reason, "Coaster needs to be reset");
    }
    if (paused) {
        return engine::fail_with(reason, "Pause is activated");
    }
    if (emergency_stop) {
        return engine::fail_with(reason, "Emergency Stop is activated");
    }
    if (semi_manual) {
        if (operating_mode == OperatingMode::maintenance_guarded) {
            return engine::fail_with(reason, "Semi Manual Block Mode not available in Shuttle Coaster Mode");
        }
        if (!allow_current_mode && block_mode == BlockMode::manual) {
            return engine::fail_with(reason, "Coaster is already in Manual Block Mode");
        }
        if (block_mode == BlockMode::automatic) {
            return true;
        }
    } else if (!allow_current_mode && block_mode == BlockMode::automatic) {
        return engine::fail_with(reason, "Coaster is already in Auto Mode");
    }
    auto const node_count = static_cast<std::uint32_t>(block_nodes.size());
    auto const node_at = [&](std::uint32_t index) {
        auto const size = block_nodes.size();
        ASSERT_VECTOR_INDEX(index, size);
        return block_nodes[index];
    };
    if (static_cast<std::int32_t>(node_count) >= 1) {
        for (std::uint32_t index = 0; index != node_count; ++index) {
            auto const* const node = node_at(index);
            if (node->train_count >= 2) {
                return engine::fail_with(reason, "A train must not occupy more than one block");
            }
            if (node->train_count != 1) {
                continue;
            }
            auto const first_train = node->train_index(0);
            for (auto other = index + 1; other < node_count; ++other) {
                auto const* const other_node = node_at(other);
                if (other_node->train_count == 0) {
                    continue;
                }
                if (other_node->train_index(0) == first_train) {
                    return engine::fail_with(reason, "Each train must be on a single block only");
                }
            }
        }
    }
    if (block_system != nullptr) {
        for (auto const& node : block_system->nodes) {
            if (node->triggers_occupied()) {
                return engine::fail_with(reason, "A train is too close to a track switch");
            }
        }
    }
    if (trains.empty()) {
        return true;
    }
    for (auto const& train : trains) {
        if (!train->on_track) {
            continue;
        }
        auto touches_section = false;
        auto touches_storage = false;
        for (auto const* const node : block_nodes) {
            auto const* const section = node->section;
            if (section == nullptr) {
                continue;
            }
            auto const section_length = section->SectionOrSegment::length(TrackTrace::backbone);
            auto const occupancy_length = train->occupancy_length;
            TrackRange intersection;
            if (!section->range.first_intersection_in(train->span_ranges, intersection)) {
                continue;
            }
            auto const smaller_length = occupancy_length < section_length ? occupancy_length : section_length;
            auto const required_length = std::fmin(smaller_length, 0.001);
            if (!(intersection.length(TrackTrace::backbone) >= required_length)) {
                continue;
            }
            touches_storage = (section->settings.type == SectionType::storage) || touches_storage;
            touches_section = true;
        }
        if (!touches_section) {
            if (operating_mode == OperatingMode::maintenance_guarded) {
                return engine::fail_with(reason, "Each train must be on a station or storage section");
            }
            return engine::fail_with(reason, "Each train must be on a block section");
        }
        if (train->lashed_to_track) {
            if (!touches_storage) {
                return engine::fail_with(reason, "Trains not on storage tracks must not be 'Lashed To Track'");
            }
            continue;
        }
        if (touches_storage) {
            return engine::fail_with(reason, "Trains on storage tracks must be 'Lashed To Track'");
        }
    }
    for (auto const& train : trains) {
        if (train->on_track && train->target_speed_active) {
            return engine::fail_with(reason, "All trains must not have 'Move Train' enabled");
        }
    }
    for (auto const& train : trains) {
        if (train->on_track && train->standstill_time < 1.0) {
            return engine::fail_with(reason, "All trains need to stop");
        }
    }
    return true;
}

bool NLCoaster::train_placed(NLTrain& train, MessageLog* log) {
    auto* const block = train.block_node;
    if (train.removed_from_track || block == nullptr) {
        return false;
    }
    auto* const section = block->section;
    ASSERT(section != nullptr);
    auto const type = section->settings.type;
    auto const& track = *section->track();
    if (track.is_closed_circuit()) {
        if (track.trace_length(TrackTrace::backbone) < train.length + 2.0) {
            if (log != nullptr) {
                log->add_error("A train is too long for the track. Increase the track length or reduce the number of cars.");
            }
            return false;
        }
    }
    auto const center = section->range.center_distance(TrackTrace::backbone);
    auto distance = train.half_length;
    if (type == SectionType::station) {
        distance = distance + style->train_shape.station_center_distance;
    }
    NLTrackPos position;
    position.assign(track.step_coord_from_distance(TrackTrace::backbone, center), track);
    auto placed = false;
    if (move_position(distance, position, TrackTrace::backbone, false, nullptr)) {
        ASSERT(block->has_block);
        auto local = block->end_position;
        auto const step = type == SectionType::storage || type == SectionType::station ? 0.0 : -1.0;
        auto moved = true;
        if (step != 0.0) {
            moved = move_position(step, local, TrackTrace::backbone, false, nullptr);
        }
        if (moved) {
            if (local.track.base_track != position.track.base_track) {
                train.position = local;
            } else {
                train.position = position.is_at_or_before(local.step_coord) ? position : local;
            }
            if (move_position(-train.half_length, train.position, TrackTrace::backbone, false, nullptr)) {
                train.on_track = true;
                if (update_train_ranges(train)) {
                    placed = place_cars(train, true);
                }
            } else {
                update_train_ranges(train);
            }
        }
    }
    if (!placed && log != nullptr) {
        log->add_error("A train does not fit on the track. Increase the track length of the track piece where the train will be placed at, or reduce the number of cars.");
    }
    return placed;
}

bool NLCoaster::trains_do_not_overlap(MessageLog* log) {
    auto const count = trains.size();
    if (count < 2) {
        return true;
    }
    for (std::size_t first_index = 0; first_index + 1 != count; ++first_index) {
        auto* const first = trains[first_index].get();
        if (!first->on_track || first_index + 1 >= count) {
            continue;
        }
        for (auto second_index = first_index + 1; second_index != count; ++second_index) {
            auto* const second = trains[second_index].get();
            if (!second->on_track) {
                continue;
            }
            if (track_ranges_intersect(first->occupied_ranges, second->occupied_ranges)) {
                if (log != nullptr) {
                    log->add_error("Two trains are overlapping with each other");
                }
                return false;
            }
        }
    }
    return true;
}

void NLCoaster::rebuild_stations() {
    stations.clear();
    if (block_system == nullptr) {
        return;
    }
    for (auto const& node : block_system->nodes) {
        auto const* const state_machine = node->station();
        if (state_machine == nullptr) {
            continue;
        }
        auto* const section = node->section;
        if (section == nullptr) {
            continue;
        }
        stations.push_back({.block = node.get(), .state_machine = state_machine, .section = section});
    }
}

bool NLCoaster::assign_trains_to_blocks(MessageLog* log) {
    std::vector<std::uint8_t> assigned;
    if (start_block_nodes.size() != 0) {
        assigned.resize(start_block_nodes.size(), 0);
    }
    auto const train_count = train_setup().train_count;
    ASSERT(train_count == trains.size());
    for (auto const& train : trains) {
        train->assign_block_node(nullptr);
    }
    if (operating_mode == OperatingMode::maintenance_guarded) {
        for (auto* const node : start_block_nodes) {
            if (node == nullptr) {
                continue;
            }
            auto const* const text = node->error_message();
            if (text == nullptr || text->empty()) {
                continue;
            }
            if (log != nullptr) {
                log->add_error(text->c_str());
            }
            return false;
        }
    }
    if (train_count == 0) {
        return true;
    }
    for (std::size_t train_index = 0; train_index != train_count; ++train_index) {
        auto* const train = trains[train_index].get();
        if (train->removed_from_track) {
            continue;
        }
        auto const& slot_name = train_setup().trains[train_index].name;
        if (slot_name.empty()) {
            continue;
        }
        auto const node_count = start_block_nodes.size();
        for (std::size_t node_index = 0; node_index != node_count; ++node_index) {
            auto* const node = start_block_nodes[node_index];
            if (*node->block_name() != slot_name) {
                continue;
            }
            if (assigned[node_index] == 0) {
                assigned[node_index] = 1;
                train->assign_block_node(node);
            }
            break;
        }
    }
    auto all_assigned = true;
    for (std::size_t train_index = 0; train_index != train_count; ++train_index) {
        auto* const train = trains[train_index].get();
        if (train->removed_from_track || train->block_node != nullptr) {
            continue;
        }
        auto const node_count = start_block_nodes.size();
        for (std::size_t node_index = 0; node_index != node_count; ++node_index) {
            if (assigned[node_index] != 0) {
                continue;
            }
            assigned[node_index] = 1;
            train->assign_block_node(start_block_nodes[node_index]);
            break;
        }
        all_assigned = all_assigned && train->block_node != nullptr;
    }
    if (log == nullptr || all_assigned) {
        return all_assigned;
    }
    log->add_error("Not all trains could be assigned to blocks. Increase the block count by adding brakes or reduce the train count.");
    return false;
}

bool NLCoaster::validate_train_placement(MessageLog* log) {
    ASSERT(train_setup().train_count == trains.size());
    auto all_placed = true;
    for (auto const& train : trains) {
        if (!train_placed(*train, log)) {
            all_placed = false;
            train->remove_from_track();
        }
    }
    auto const result = all_placed ? trains_do_not_overlap(log) : false;
    for (auto const& train : trains) {
        if (!train->on_track) {
            continue;
        }
        update_car_frames(*train);
        for (auto const& gear : train->gears) {
            gear->update_rendered_objects();
        }
        for (auto const& car : train->cars) {
            car->update_rendered_objects();
        }
    }
    return result;
}

namespace {
struct BoundsAccumulator {
    bool empty = true;
    engine::Vector3<float> minimum;
    engine::Vector3<float> maximum;

    void add(float x, float y, float z) {
        if (empty) {
            minimum = {.x = x, .y = y, .z = z};
            maximum = minimum;
            empty = false;
            return;
        }
        minimum.x = minimum.x > x ? x : minimum.x;
        maximum.x = maximum.x < x ? x : maximum.x;
        minimum.y = minimum.y > y ? y : minimum.y;
        maximum.y = maximum.y < y ? y : maximum.y;
        minimum.z = minimum.z > z ? z : minimum.z;
        maximum.z = maximum.z < z ? z : maximum.z;
    }

    void add(engine::Vector3<double> const& position) {
        add(static_cast<float>(position.x), static_cast<float>(position.y), static_cast<float>(position.z));
    }
};
}

void NLCoaster::process_track_changes() {
    BoundsAccumulator accumulator;
    auto const custom_track_count = static_cast<std::uint32_t>(custom_tracks.size());
    if (static_cast<std::int32_t>(custom_track_count) >= 1) {
        for (std::uint32_t track_index = 0; track_index != custom_track_count; ++track_index) {
            auto const* const track = custom_track_at(static_cast<std::int32_t>(track_index));
            auto const vertex_count = static_cast<std::uint32_t>(track->vertices.size());
            if (static_cast<std::int32_t>(vertex_count) < 1) {
                continue;
            }
            for (std::uint32_t vertex_index = 0; vertex_index != vertex_count; ++vertex_index) {
                accumulator.add(track->vertex(static_cast<std::int32_t>(vertex_index))->position);
            }
        }
    }
    auto const special_track_count = static_cast<std::uint32_t>(special_tracks.size());
    if (static_cast<std::int32_t>(special_track_count) >= 1) {
        for (std::uint64_t special_index = 0; special_index != special_track_count; ++special_index) {
            auto const& special_tracks = this->special_tracks;
            ASSERT_VECTOR_INDEX(special_index, special_tracks.size());
            auto const* const special_track = special_tracks[special_index].get();
            auto const next_count = static_cast<std::uint32_t>(special_track->next_connections.size());
            if (static_cast<std::int32_t>(next_count) >= 1) {
                for (std::uint32_t index = 0; index != next_count; ++index) {
                    accumulator.add(special_track->next_connection_position(static_cast<std::int32_t>(index)));
                }
            }
            auto const previous_count = static_cast<std::uint32_t>(special_track->previous_connections.size());
            if (static_cast<std::int32_t>(previous_count) >= 1) {
                for (std::uint32_t index = 0; index != previous_count; ++index) {
                    accumulator.add(special_track->previous_connection_position(static_cast<std::int32_t>(index)));
                }
            }
        }
    }
    if (accumulator.empty) {
        bounds.center = {};
        bounds.half_extents = {};
        return;
    }
    auto const heartline = heartline_offset(style.get());
    auto const margin = std::sqrt(heartline.x * heartline.x + heartline.y * heartline.y) * 1.1 + 0.1;
    auto const widened_minimum = engine::Vector3<float>{
        .x = static_cast<float>(static_cast<double>(accumulator.minimum.x) - margin),
        .y = static_cast<float>(static_cast<double>(accumulator.minimum.y) - margin),
        .z = static_cast<float>(static_cast<double>(accumulator.minimum.z) - margin),
    };
    auto const widened_maximum = engine::Vector3<float>{
        .x = static_cast<float>(margin + static_cast<double>(accumulator.maximum.x)),
        .y = static_cast<float>(margin + static_cast<double>(accumulator.maximum.y)),
        .z = static_cast<float>(margin + static_cast<double>(accumulator.maximum.z)),
    };
    bounds.set_from_minimum_and_maximum(widened_minimum, widened_maximum);
}

void NLCoaster::collect_building_storage_sections(std::vector<StationPair>* pairs) const {
    std::vector<NLSection*> station_sections;
    pairs->clear();
    auto const track_count = static_cast<std::uint32_t>(tracks.size());
    if (static_cast<std::int32_t>(track_count) >= 1) {
        for (std::uint64_t track_position = 0; track_position != track_count; ++track_position) {
            auto const& sections = track_at(static_cast<std::uint32_t>(track_position)).segmentation()->sections;
            for (auto* const section : sections) {
                if (section->settings.type != SectionType::station) {
                    continue;
                }
                station_sections.push_back(section);
            }
        }
    }
    if (station_sections.size() < 2) {
        return;
    }
    auto section_iterator = station_sections.begin();
    while (section_iterator != station_sections.end()) {
        auto* const section = *section_iterator;
        bool section_is_first = false;
        std::int32_t section_count = 0;
        auto* const partner = find_parallel_station(section, &station_sections, &section_is_first, &section_count);
        if (partner == nullptr) {
            ++section_iterator;
            continue;
        }
        bool partner_is_first = false;
        std::int32_t partner_count = 0;
        if (find_parallel_station(partner, &station_sections, &partner_is_first, &partner_count) != section || section_is_first == partner_is_first ||
            section_count != partner_count) {
            ++section_iterator;
            continue;
        }
        pairs->push_back({
            .first = section_is_first ? partner : section,
            .second = section_is_first ? section : partner,
            .segment_count = section_count,
        });
        station_sections.erase(std::find(station_sections.begin(), station_sections.end(), section));
        station_sections.erase(std::find(station_sections.begin(), station_sections.end(), partner));
        if (station_sections.empty()) {
            return;
        }
        section_iterator = station_sections.begin();
    }
}

void NLCoaster::apply_switch_motion(std::int32_t special_track_index, SwitchMotion motion) const {
    auto* const special_track = special_track_at_index(special_track_index);
    if (special_track == nullptr) {
        return;
    }
    auto* const switch_track = const_cast<SwitchTrackSpecialTrack*>(special_track->as_switch_track());
    if (switch_track == nullptr) {
        return;
    }
    SwitchTrackStyle const switch_style{
        .default_track = switch_track->default_track,
        .mirrored = switch_track->mirrored,
        .motion = motion,
        .display_structure = switch_track->display_structure,
    };
    switch_track->set_style(switch_style);
}

namespace {
constexpr std::size_t MAXIMUM_CARS_PER_TRAIN = 32;

constexpr std::size_t MAXIMUM_TRAINS = 0x20;

constexpr std::uint32_t SPECIAL_TRACK_ADDED_CHANGES = 0x2002;

NLSpecialTrack const* find_special_track(Track const& track) {
    if (track.base_track == nullptr) {
        return nullptr;
    }
    auto* const branch = track.base_track->as_branch_track();
    return branch != nullptr ? branch->special_track : nullptr;
}

bool special_track_name_taken(std::vector<Track> const& tracks, std::string const& name) {
    for (auto const& track : tracks) {
        auto const* const special_track = find_special_track(track);
        if (special_track != nullptr && special_track->name() == name) {
            return true;
        }
    }
    return false;
}
}

std::string NLCoaster::unnamed_special_track_name() {
    std::vector<Track> tracks;
    collect_tracks(tracks);
    std::string name;
    auto number = 1;
    do {
        name.assign("Unnamed Special Track ");
        name.append(std::to_string(number));
        ++number;
    } while (special_track_name_taken(tracks, name));
    return name;
}

void NLCoaster::collect_tracks(std::vector<Track>& tracks) {
    tracks.clear();
    for (auto const& custom : custom_tracks) {
        tracks.push_back({.base_track = custom.get()});
    }
    for (auto const& special : special_tracks) {
        auto& branch_tracks = special->branch_tracks;
        auto const count = static_cast<std::int32_t>(branch_tracks.size());
        for (std::int64_t index = 0; index < count; ++index) {
            ASSERT_VECTOR_INDEX(static_cast<std::size_t>(index), branch_tracks.size());
            tracks.push_back({.base_track = branch_tracks[index].get()});
        }
    }
}

void NLCoaster::rebuild_tracks() {
    collect_tracks(tracks);
}

void NLCoaster::remove_custom_track(std::int32_t index) {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT_VECTOR_INDEX(position, custom_tracks.size());
    auto track = std::move(custom_tracks[position]);
    track->release_pick_objects();
    track->owner_coaster = nullptr;
    custom_tracks.erase(custom_tracks.begin() + static_cast<std::ptrdiff_t>(position));
    track.reset();
    collect_tracks(tracks);
    if (tracks_changes) {
        changes |= 0x2004u;
    }
}

void NLCoaster::finish() {
    auto const count = static_cast<std::uint32_t>(custom_tracks.size());
    for (auto index = static_cast<std::int32_t>(count) - 1; index >= 0; --index) {
        auto* const track = custom_track_at(index);
        if (static_cast<std::uint32_t>(track->vertices.size()) != 0) {
            continue;
        }
        if (auto* const next = const_cast<NLSpecialTrack*>(track->next_special_track); next != nullptr) {
            next->connect_previous(track->next_connection_index, nullptr);
            track->set_next_special_track(nullptr, -1);
        }
        if (auto* const previous = const_cast<NLSpecialTrack*>(track->previous_special_track); previous != nullptr) {
            previous->connect_next(track->previous_connection_index, nullptr);
            track->set_previous_special_track(nullptr, -1);
        }
        remove_custom_track(index);
    }
}

void NLCoaster::add_custom_track(std::int32_t index) {
    auto& custom_tracks = this->custom_tracks;
    ASSERT(index >= 0 && custom_tracks.size() >= static_cast<std::uint32_t>(index));
    custom_tracks.insert(custom_tracks.begin() + index, engine::IntrusivePointer<CustomTrack>(new CustomTrack(this)));
    collect_tracks(tracks);
    if (tracks_changes) {
        changes |= 0x2004u;
    }
}

bool NLCoaster::add_special_track(SpecialTrackType type) {
    std::unique_ptr<NLSpecialTrack> special_track;
    if (type == SpecialTrackType::transfer_table || type == SpecialTrackType::tilt_track) {
        special_track = std::make_unique<TransferTableSpecialTrack>(type, unnamed_special_track_name().c_str());
    } else if (type == SpecialTrackType::switch_track_merge) {
        special_track = std::make_unique<SwitchTrackMergeSpecialTrack>(unnamed_special_track_name().c_str());
    } else if (type == SpecialTrackType::switch_track_fork) {
        special_track = std::make_unique<SwitchTrackForkSpecialTrack>(unnamed_special_track_name().c_str());
    } else {
        return false;
    }
    special_track->set_owner(this);
    special_tracks.push_back(std::move(special_track));
    collect_tracks(tracks);
    if (tracks_changes) {
        changes |= SPECIAL_TRACK_ADDED_CHANGES;
    }
    return true;
}

std::unique_ptr<NLSpecialTrack> NLCoaster::remove_special_track(std::int32_t index) {
    auto const position = special_tracks.begin() + static_cast<std::int64_t>(index);
    auto removed = std::move(*position);
    removed->set_owner(nullptr);
    for (auto const& branch : removed->branch_tracks) {
        branch->release_hosted_objects();
    }
    removed->release_hosted_objects();
    special_tracks.erase(position);
    collect_tracks(tracks);
    if (tracks_changes) {
        changes |= SPECIAL_TRACK_ADDED_CHANGES;
    }
    return removed;
}

void NLCoaster::insert_special_track(std::int32_t index, std::unique_ptr<NLSpecialTrack>& special_track) {
    special_track->set_owner(this);
    special_tracks.insert(special_tracks.begin() + static_cast<std::int64_t>(index), std::move(special_track));
    collect_tracks(tracks);
    if (tracks_changes) {
        changes |= SPECIAL_TRACK_ADDED_CHANGES;
    }
}

void NLCoaster::rebuild_trains(bool clear_existing, bool recreate) {
    if (clear_existing || recreate) {
        while (!trains.empty()) {
            trains.back()->owner_coaster = nullptr;
            trains.pop_back();
        }
    }
    auto const target = static_cast<std::size_t>(train_setup().train_count);
    while (trains.size() < target) {
        auto train = style->build_train(train_setup().cars_per_train);
        ASSERT(train != nullptr);
        train->owner_coaster = this;
        trains.push_back(std::move(train));
    }
    while (trains.size() > target) {
        trains.back()->owner_coaster = nullptr;
        trains.pop_back();
    }
    auto const count = static_cast<std::int32_t>(trains.size());
    for (std::int32_t index = 0; index < count; ++index) {
        ASSERT(static_cast<std::size_t>(index) != MAXIMUM_TRAINS);
        auto* const train = trains[index].get();
        train->index = static_cast<std::uint8_t>(index);
        train->apply_slot(train_setup().trains[index]);
    }
    update_friction_model();
}

NLCoaster::NLCoaster() {
    message_log_owner = std::make_unique<MessageLogOwner>();
    message_log_owner->owner_coaster = this;
    message_log_owner->message_entity.reset(new CoasterIntern::SpecialSplinePickObject(this));
    first_edit_object = std::make_unique<EditObject>();
    second_edit_object = std::make_unique<EditObject>();
    train_setup().train_count = 1;
    style = find_coaster_style(CoasterStyleId::schwarzkopf_classic_looping, false);
    style->ensure_loading_completed();
    auto const cars = static_cast<std::uint32_t>(style->train_shape.typical_car_count);
    train_setup().cars_per_train = static_cast<std::uint8_t>(cars > 1 ? std::min<std::uint32_t>(cars, MAXIMUM_CARS_PER_TRAIN) : 1);
    heartline_offset_source = style->default_heartline_offset_source;
    custom_heartline_offset = {};
    changes = 0;
    intern = std::make_unique<CoasterIntern>(this);
    supports = std::make_unique<Supports>();
    supports->coaster = this;
    rebuild_trains(true, true);
}

NLCoaster::~NLCoaster() {
    {
        engine::JobState job_state;
        block_system.reset();
        refresh_intern();
        intern->clear(&job_state);
        intern->owner_coaster = nullptr;
        intern.reset();
        for (auto& slot : custom_tracks) {
            slot->owner_coaster = nullptr;
            slot.reset();
        }
        for (auto& slot : special_tracks) {
            slot->set_owner(nullptr);
            slot.reset();
        }
        for (auto const& train : trains) {
            train->owner_coaster = nullptr;
        }
        style.reset();
        if (supports != nullptr) {
            supports->coaster = nullptr;
            supports.reset();
        }
        friction_model.reset();
        if (!script_states.empty() || script_runner != nullptr) {
            engine::log_warning("NLCoaster::~NLCoaster: script states left!\n");
        }
        message_log_owner->owner_coaster = nullptr;
    }
    second_edit_object.reset();
    first_edit_object.reset();
    script_states.clear();
    trains.clear();
    supports.reset();
    message_log_owner.reset();
}

void const* NLCoaster::query_interface(void const* identifier) const {
    if (identifier == coaster_interface()) {
        return this;
    }
    return engine::BaseObject::query_interface(identifier);
}

namespace {
constexpr auto COMB_SAMPLING_FRACTION = 0.3;

constexpr std::int32_t TUBE_POINT_COUNT = 4;

constexpr std::int32_t BLOCKS_TUBE_POINT_COUNT = 6;

constexpr float COMB_LINE_WIDTH = 3.0f;

constexpr auto G_FORCE_SCALE_FACTOR = 1.9f;

constexpr auto G_FORCE_SCALE_OFFSET = 0.1f;

constexpr std::int64_t SPEED_COMB_PICK_INDEX = 0;

constexpr std::int64_t G_FORCE_COMB_PICK_INDEX = 1;

constexpr std::int64_t TIME_COMB_PICK_INDEX = 2;
}

void NLCoaster::add_tube(EditObject* edit_object, Track* track) {
    DummyLightingTubeSplineColorGenerator colors;
    add_track_tube_edit_object(edit_object, track, &colors, TUBE_POINT_COUNT, 0.75, 0.05f);
}

CoasterCombSplineBoxGenerator NLCoaster::comb_box_generator(EditObject* edit_object, CoasterSplineDataConverter* converter, float scale_x, float scale_y,
                                                              bool mirrored) {
    auto* const message_entity = static_cast<CoasterIntern::SpecialSplinePickObject*>(message_log_owner->message_entity.get());
    return CoasterCombSplineBoxGenerator(&message_entity->comb_points, edit_object, converter, {.x = 0.05f, .y = 0.08f},
                                           {.x = scale_x, .y = scale_y}, mirrored);
}

void NLCoaster::add_radius_comb(EditObject* edit_object, Track* track, std::uint32_t layers, bool mirrored) {
    edit_object->render_layers =layers;
    edit_object->pick.depth_offset = COMB_LINE_WIDTH;
    auto const comb_size = settings_instance()->radius_comb_size;
    add_tube(edit_object, track);
    auto const scale = comb_size * 140.0f + 10.0f;
    CoasterRadiusCombSplineGenerator generator;
    CoasterRadiusSplineDataConverter converter;
    auto box = comb_box_generator(edit_object, &converter, scale, scale, mirrored);
    visit_track_samples(COMB_SAMPLING_FRACTION, track, &generator, &box);
    edit_object->clear_handle_pick();
}

void NLCoaster::add_speed_comb(EditObject* edit_object, Track* track) {
    compute_track_speeds();
    edit_object->render_layers =0x4000000;
    edit_object->pick.depth_offset = COMB_LINE_WIDTH;
    auto const comb_size = settings_instance()->speed_comb_size;
    add_tube(edit_object, track);
    edit_object->bind_pick(message_log_owner->message_entity.get(), SPEED_COMB_PICK_INDEX, true, false, false);
    auto const scale = comb_size * 0.29000002f + 0.01f;
    SpeedSampleProducer generator;
    CoasterSpeedSplineDataConverter converter;
    auto box = comb_box_generator(edit_object, &converter, scale, scale, 1);
    visit_track_samples(COMB_SAMPLING_FRACTION, track, &generator, &box);
    edit_object->clear_handle_pick();
}

void NLCoaster::add_g_force_comb(EditObject* edit_object, Track* track) {
    compute_track_speeds();
    edit_object->render_layers =0x8000000;
    edit_object->pick.depth_offset = COMB_LINE_WIDTH;
    auto const* const settings = settings_instance();
    auto const vertical_size = settings->vertical_g_force_comb_size;
    auto const horizontal_size = settings->horizontal_g_force_comb_size;
    add_tube(edit_object, track);
    edit_object->bind_pick(message_log_owner->message_entity.get(), G_FORCE_COMB_PICK_INDEX, true, false, false);
    auto const scale_x = G_FORCE_SCALE_FACTOR * horizontal_size + G_FORCE_SCALE_OFFSET;
    auto const scale_y = G_FORCE_SCALE_FACTOR * vertical_size + G_FORCE_SCALE_OFFSET;
    CurvatureSampleProducer generator;
    CoasterGForceSplineDataConverter converter;
    auto box = comb_box_generator(edit_object, &converter, scale_x, scale_y, 0);
    visit_track_samples(COMB_SAMPLING_FRACTION, track, &generator, &box);
    edit_object->clear_handle_pick();
}

void NLCoaster::add_blocks_tube(EditObject* edit_object, Track* track) {
    edit_object->render_layers =0x800000;
    edit_object->pick.depth_offset = COMB_LINE_WIDTH;
    BlocksTubeSplineColorGenerator colors;
    add_track_tube_edit_object(edit_object, track, &colors, BLOCKS_TUBE_POINT_COUNT, 0.5, 0.1f);
    edit_object->clear_handle_pick();
}

void NLCoaster::add_time_comb(EditObject* edit_object, Track* track) {
    auto const comb_size = settings_instance()->time_comb_size;
    compute_refined_track_speeds();
    edit_object->render_layers =0x10000000;
    edit_object->pick.depth_offset = COMB_LINE_WIDTH;
    add_tube(edit_object, track);
    edit_object->bind_pick(message_log_owner->message_entity.get(), TIME_COMB_PICK_INDEX, true, false, false);
    auto const base_scale = (1.0f - comb_size) + comb_size * 5.0f;
    CoasterTimeCombSplineGenerator generator;
    CoasterCombSplineMaxTime extents;
    auto const track_count = static_cast<std::int32_t>(tracks.size());
    if (track_count > 0) {
        for (std::size_t index = 0; index != static_cast<std::uint32_t>(track_count); ++index) {
            ASSERT_VECTOR_INDEX(index, tracks.size());
            visit_track_samples(COMB_SAMPLING_FRACTION, tracks.data() +index, &generator, &extents);
        }
    }
    CoasterTimeCombSplineDataConverter converter;
    auto scale = base_scale;
    auto const maximum = extents.maximum;
    auto const minimum = extents.minimum;
    if (maximum >= 0x1p-22) {
        scale = static_cast<float>(static_cast<double>(base_scale) / maximum);
    } else if (minimum <= -0x1p-22) {
        auto const divided = static_cast<float>(static_cast<double>(base_scale) / std::fabs(minimum));
        auto const quartered = base_scale * 0.25f;
        scale = (maximum == 0.0 && minimum == -1.0) ? quartered : divided;
    }
    auto box = comb_box_generator(edit_object, &converter, scale, scale, 0);
    visit_track_samples(COMB_SAMPLING_FRACTION, track, &generator, &box);
    edit_object->clear_handle_pick();
}

void NLCoaster::add_track_comb_handles(EditObject* edit_object, SplineViewBit const* view_mask) {
    auto const track_count = static_cast<std::int32_t>(tracks.size());
    if (track_count < 1) {
        return;
    }
    for (std::size_t index = 0; index != static_cast<std::uint32_t>(track_count); ++index) {
        ASSERT_VECTOR_INDEX(index, tracks.size());
        auto* const track = tracks.data() +index;
        if (has_flag(*view_mask, SplineViewBit::radius_comb_xy)) {
            add_radius_comb(edit_object, track, 0x1000000, 0);
        }
        if (has_flag(*view_mask, SplineViewBit::radius_comb_single)) {
            add_radius_comb(edit_object, track, 0x2000000, 1);
        }
        if (has_flag(*view_mask, SplineViewBit::speed_comb)) {
            add_speed_comb(edit_object, track);
        }
        if (has_flag(*view_mask, SplineViewBit::g_force_comb)) {
            add_g_force_comb(edit_object, track);
        }
        if (has_flag(*view_mask, SplineViewBit::blocks)) {
            add_blocks_tube(edit_object, track);
        }
        if (has_flag(*view_mask, SplineViewBit::time_comb)) {
            add_time_comb(edit_object, track);
        }
    }
}

namespace {
std::int32_t scaled_pixels(float scale, float factor) {
    auto const scaled = scale * factor;
    auto const rounding = !(scaled >= 0.0f) ? -0.49999988f : 0.5f;
    return engine::saturating_truncation(scaled + rounding);
}
}

void NLCoaster::build_edit_handles(EditObjectGroup* objects, void const* hovered_pick_object, std::int64_t marker, SplineViewBit const* view_mask,
                                   std::uint64_t selected_value) {
    engine::JobState job;
    EditHandleGizmoMeshes const gizmo_meshes = {.move_all = EditorGizmoLibrary::find_shared_mesh(&job, "moveall"),
                                                .move_all_selected = EditorGizmoLibrary::find_shared_mesh(&job, "moveall_sel"),
                                                .move_x = EditorGizmoLibrary::find_shared_mesh(&job, "movex"),
                                                .move_x_selected = EditorGizmoLibrary::find_shared_mesh(&job, "movex_sel"),
                                                .move_y = EditorGizmoLibrary::find_shared_mesh(&job, "movey"),
                                                .move_y_selected = EditorGizmoLibrary::find_shared_mesh(&job, "movey_sel"),
                                                .move_z = EditorGizmoLibrary::find_shared_mesh(&job, "movez"),
                                                .move_z_selected = EditorGizmoLibrary::find_shared_mesh(&job, "movez_sel"),
                                                .rotate_x = EditorGizmoLibrary::find_shared_mesh(&job, "rotatex"),
                                                .rotate_x_selected = EditorGizmoLibrary::find_shared_mesh(&job, "rotatex_sel"),
                                                .rotate_y = EditorGizmoLibrary::find_shared_mesh(&job, "rotatey"),
                                                .rotate_y_selected = EditorGizmoLibrary::find_shared_mesh(&job, "rotatey_sel"),
                                                .rotate_z = EditorGizmoLibrary::find_shared_mesh(&job, "rotatez"),
                                                .rotate_z_selected = EditorGizmoLibrary::find_shared_mesh(&job, "rotatez_sel")};
    auto* const disc_mesh_white = editor_disc_mesh_white(&job);
    auto const scale = engine::gui::scale();
    auto const pixel_22 = scaled_pixels(scale, 22.0f);
    auto const pixel_49 = scaled_pixels(scale, 49.0f);
    auto const pixel_136 = scaled_pixels(scale, 136.0f);
    auto const pixel_50 = scaled_pixels(scale, 50.0f);
    auto const pixel_28 = scaled_pixels(scale, 28.0f);
    auto* const message_entity = static_cast<CoasterIntern::SpecialSplinePickObject*>(message_log_owner->message_entity.get());
    message_entity->comb_points.clear();
    ASSERT(objects->count >= 1 && objects->objects[0] != nullptr);
    ASSERT(static_cast<std::uint32_t>(objects->count) >= 2 && objects->objects[1] != nullptr);
    ASSERT(static_cast<std::uint32_t>(objects->count) >= 3 && objects->objects[2] != nullptr);
    EditHandleContext const context = {.coaster = this,
                                       .objects = objects,
                                       .hovered_pick_object = hovered_pick_object,
                                       .marker = marker,
                                       .view_mask = view_mask,
                                       .selected_value = selected_value,
                                       .job = &job,
                                       .edit_object = objects->objects[0],
                                       .global_object = objects->objects[1],
                                       .local_object = objects->objects[2],
                                       .disc_mesh_white = disc_mesh_white,
                                       .gizmo_meshes = &gizmo_meshes,
                                       .pixel_22 = pixel_22,
                                       .pixel_28 = pixel_28,
                                       .pixel_49 = pixel_49,
                                       .pixel_50 = pixel_50,
                                       .pixel_136 = pixel_136};
    add_track_comb_handles(context.edit_object, view_mask);
    context.add_custom_track_handles();
    for (auto iterator = special_tracks.begin(); iterator != special_tracks.end(); ++iterator) {
        context.add_special_track(iterator->get());
    }
    context.add_support_handles();
}

namespace {
constexpr std::uint32_t coaster_changed_flag = 0x2000;

constexpr std::uint32_t edit_objects_changed_flags = 0x2040;

template <typename Element>
Element const& checked_element(std::vector<Element> const& elements, std::size_t index) {
    ASSERT_VECTOR_INDEX(index, elements.size());
    return elements[index];
}
}

void NLCoaster::update_edit_objects(EditObjectGroup* objects, void const* hovered_pick_object, std::int64_t marker, SplineViewBit const* view_mask,
                                    std::uint64_t selected_value, bool is_editor_coaster) {
    if (step_point_pos_and_length_update_only || frozen) {
        return;
    }
    if (!built) {
        return;
    }
    if (hide_wireframe && editor_instance == nullptr) {
        return;
    }
    if ((changes & edit_objects_changed_flags) != 0) {
        changes &= ~edit_objects_changed_flags;
        build_track_edit_objects(is_editor_coaster);
        build_train_edit_objects();
    }
    if (objects != nullptr) {
        auto const mask = *view_mask;
        build_edit_handles(objects, hovered_pick_object, marker, &mask, selected_value);
    }
    intern_refresh_pending = true;
}

void NLCoaster::clear_editor_selection() {
    for (auto const& track : custom_tracks) {
        auto const point_count = static_cast<std::int32_t>(track->track_points.size());
        for (std::int32_t index = 0; index < point_count; ++index) {
            auto* const point = track->track_point(index);
            point->set_pick_selected(0, 0);
        }
        auto const vertex_count = static_cast<std::uint32_t>(track->vertices.size());
        for (std::size_t index = 0; index < vertex_count; ++index) {
            ASSERT_VECTOR_INDEX(index, track->vertices.size());
            auto* const vertex = track->vertices[index].get();
            vertex->set_pick_selected(0, 0);
        }
    }
    if (tracks_changes != 0) {
        changes |= coaster_changed_flag;
    }
}

void NLCoaster::reset_for_edit() {
    for (auto const& train : trains) {
        train->remove_from_track();
    }
    if (auto* const block_system = this->block_system.get(); block_system != nullptr) {
        for (auto const& node : block_system->nodes) {
            node->train_mask = 0;
            node->train_count = 0;
        }
    }
    assign_trains_to_blocks(nullptr);
    validate_train_placement(nullptr);
    auto const special_track_count = static_cast<std::uint32_t>(special_tracks.size());
    for (std::size_t index = 0; index < special_track_count; ++index) {
        auto* const special_track = checked_element(special_tracks, index).get();
        special_track->reset_for_edit();
    }
}

namespace {
constexpr std::uint32_t EDIT_OBJECT_RENDER_LAYERS = 0x40;

constexpr float EDIT_OBJECT_DEPTH_OFFSET = 2.0f;

constexpr double ROUNDING_TOWARD_ZERO = -0x1.ffffffffffffcp-2;

constexpr std::array<std::uint32_t, 5> SECTION_COLORS = {0xff005a8c, 0xff00ff00, 0xff00ffff, 0xffff00ff, 0xffc05a5a};

constexpr std::size_t MAXIMUM_SLOT_COUNT = 8;

struct SlotPoint {
    double first_extent;
    double second_extent;
    engine::Vector3<float> position;
    engine::Vector2<float> rail;
};

EditObject* acquire_track_edit_object(Track const* track) {
    auto* edit_object = track->branch_frame_holder();
    if (edit_object == nullptr) {
        track->assign_branch_frame_holder(std::make_unique<EditObject>());
        edit_object = track->branch_frame_holder();
        ASSERT(edit_object != nullptr);
    }
    edit_object->reset();
    edit_object->render_layers = EDIT_OBJECT_RENDER_LAYERS;
    edit_object->clear_handle_pick();
    return edit_object;
}

void draw_slot_lines(EditObject* edit_object, engine::Matrix4x3rm<float> const& frame, SlotPoint* slots, std::size_t count, double distance,
                     double first_tangent, double second_tangent, double first_radius, double second_radius, double segment_length) {
    for (std::size_t index = 0; index != count; ++index) {
        auto& slot = slots[index];
        if (second_tangent != 0.0) {
            if (first_tangent != 0.0) {
                auto const extent = static_cast<float>(first_tangent * static_cast<double>(slot.rail.x));
                if (extent > 0.0f && distance < static_cast<double>(extent)) {
                    continue;
                }
            } else if (first_radius > 0.0) {
                auto const extent = static_cast<float>(slot.first_extent);
                if (extent > 0.0f && distance < static_cast<double>(extent)) {
                    continue;
                }
            }
            auto const extent = static_cast<float>(second_tangent * static_cast<double>(slot.rail.x));
            if (extent < 0.0f && distance >= segment_length + static_cast<double>(extent)) {
                continue;
            }
        } else {
            if (first_tangent != 0.0) {
                auto const extent = static_cast<float>(first_tangent * static_cast<double>(slot.rail.x));
                if (extent > 0.0f && distance < static_cast<double>(extent)) {
                    continue;
                }
            } else if (first_radius > 0.0) {
                auto const extent = static_cast<float>(slot.first_extent);
                if (extent > 0.0f && distance < static_cast<double>(extent)) {
                    continue;
                }
            }
            if (second_radius > 0.0) {
                auto const extent = static_cast<float>(slot.second_extent);
                if (extent < 0.0f && distance >= segment_length + static_cast<double>(extent)) {
                    continue;
                }
            }
        }
        auto const moved = frame.transform_point_xy(slot.rail);
        edit_object->add_line(&slot.position, &moved);
        slot.position = moved;
    }
}
}

void NLCoaster::build_track_edit_objects(bool is_editor_coaster) {
    auto* const first_object = first_edit_object.get();
    first_object->reset();
    first_object->render_layers = EDIT_OBJECT_RENDER_LAYERS;
    first_object->clear_handle_pick();
    auto* const track_style = style->track_style.get();
    NLSection const* shared_section = nullptr;
    auto const first_count = tracks.size();
    if (static_cast<std::int32_t>(first_count) >= 1) {
        for (std::uint64_t index = 0; index != static_cast<std::uint32_t>(first_count); ++index) {
            auto const size = static_cast<std::uint64_t>(tracks.size());
            ASSERT_VECTOR_INDEX(index, size);
            auto const* const segmentation = tracks[index].segmentation();
            auto running = shared_section;
            auto conflicting = false;
            for (auto* const segment : segmentation->segments) {
                if (!segment->selected) {
                    continue;
                }
                auto const* const section = segment->section;
                if (running == nullptr) {
                    running = section;
                    continue;
                }
                if (section == running) {
                    continue;
                }
                conflicting = true;
                break;
            }
            if (conflicting) {
                shared_section = nullptr;
                break;
            }
            shared_section = running;
        }
    }
    auto const second_count = tracks.size();
    if (static_cast<std::int32_t>(second_count) >= 1) {
        for (std::uint64_t index = 0; index != static_cast<std::uint32_t>(second_count); ++index) {
            auto const size = static_cast<std::uint64_t>(tracks.size());
            ASSERT_VECTOR_INDEX(index, size);
            auto const* const track = &tracks[index];
            auto const has_flag = track->is_movable_branch();
            EditObject* edit_object = nullptr;
            if (!has_flag) {
                edit_object = first_edit_object.get();
                edit_object->pick.depth_offset = EDIT_OBJECT_DEPTH_OFFSET;
            } else {
                edit_object = acquire_track_edit_object(track);
                edit_object->pick.depth_offset = EDIT_OBJECT_DEPTH_OFFSET;
            }
            auto const track_width = track_style->core.track_width;
            engine::Entity* pick = nullptr;
            auto has_pick = false;
            if (is_editor_coaster) {
                pick = track->pick_object();
                has_pick = pick != nullptr;
            }
            if (!has_pick) {
                edit_object->clear_handle_pick();
                pick = nullptr;
            }
            TrackEndExtents extents;
            track->end_extents(extents);
            auto const first_tangent = std::tan(extents.first_slope);
            auto const second_tangent = std::tan(extents.second_slope);
            auto const first_radius = extents.first_radius;
            auto const second_radius = extents.second_radius;
            auto const first_radius_offset = extents.first_radius_offset;
            auto const second_radius_offset = extents.second_radius_offset;
            auto* const segmentation = track->segmentation();
            auto const segment_count = static_cast<std::uint32_t>((segmentation->segments.end() - segmentation->segments.begin()));
            if (static_cast<std::int32_t>(segment_count) >= 1) {
                auto const half_width = track_width * 0.5;
                auto const world_space = !has_flag;
                auto const negated_first_shear = -static_cast<float>(first_tangent);
                auto const negated_second_shear = -static_cast<float>(second_tangent);
                auto const first_sign = -(first_radius < 0.0 ? -1.0 : 1.0);
                auto const first_radius_squared = first_radius * first_radius;
                auto const second_radius_squared = second_radius * second_radius;
                auto const second_sign = second_radius < 0.0 ? -1.0 : 1.0;
                auto const first_slope_extent = std::fabs(half_width * first_tangent);
                auto const second_slope_extent = std::fabs(half_width * second_tangent);
                for (std::uint32_t segment_index = 0; segment_index != segment_count; ++segment_index) {
                    auto* const segment = segmentation->segments.data()[segment_index];
                    auto const start_distance = track->trace_distance(TrackTrace::center, segment->range.range_start);
                    auto const end_distance = track->trace_distance(TrackTrace::center, segment->range.range_end);
                    auto const wraps = segment->range.range_over_end;
                    auto const track_length = track->trace_length(TrackTrace::center);
                    auto const segment_length = (end_distance - start_distance) + (!wraps ? -0.0 : track_length);
                    if (!(segment_length > 0.0)) {
                        continue;
                    }
                    auto const piece_ratio = segment_length / 0.4;
                    auto const rounded_pieces = engine::saturating_truncation(piece_ratio + (piece_ratio < 0.0 ? ROUNDING_TOWARD_ZERO : 0.5));
                    auto const piece_count = rounded_pieces != 0 ? rounded_pieces : 1;
                    std::uint32_t color = 0;
                    auto binds_pick = has_pick;
                    if (!is_editor_coaster) {
                        color = style_settings.wireframe_color;
                        binds_pick = has_pick;
                    } else {
                        auto selected = false;
                        if (has_pick) {
                            selected = static_cast<PickObject*>(pick)->pick_selected(segment->pick_index);
                        }
                        if (selected) {
                            color = 0xffffffffu;
                        } else if (segment->section == shared_section) {
                            color = 0xff909090u;
                        } else {
                            auto const type_index = static_cast<std::uint32_t>(static_cast<std::uint8_t>(segment->section->settings.type)) - 1;
                            color = type_index > 4 ? 0xffff9000u : SECTION_COLORS[type_index];
                        }
                    }
                    edit_object->set_color(color);
                    if (binds_pick) {
                        edit_object->bind_pick(pick, segment->pick_index, false, false, false);
                    }
                    EditObjectMatrixStack stack(edit_object);
                    engine::Matrix4x3rm<float> start_frame;
                    track->single_precision_frame_at_distance(TrackTrace::center, start_distance, world_space, start_frame);
                    auto const slot_index = track_style->mapped_slot(segment);
                    if (first_tangent != 0.0) {
                        engine::Matrix4x3rm<float> shear = engine::Matrix4x3rm<float>::identity();
                        shear.rows[2][0] = negated_first_shear;
                        start_frame = start_frame * shear;
                        stack.push(start_frame);
                        track_style->add_slot_edit_objects(&stack, slot_index);
                        stack.pop();
                    }
                    engine::Matrix4x3rm<float> end_frame;
                    track->single_precision_frame_at_distance(TrackTrace::center, end_distance, world_space, end_frame);
                    std::array<SlotPoint, MAXIMUM_SLOT_COUNT> slots;
                    std::size_t slot_count = 0;
                    while (slot_count != MAXIMUM_SLOT_COUNT) {
                        auto const* const rail = track_style->rail_position(static_cast<std::uint32_t>(slot_count), slot_index);
                        if (rail == nullptr) {
                            break;
                        }
                        auto& slot = slots[slot_count];
                        slot.rail = *rail;
                        auto const square = rail->x * rail->x;
                        auto const squared = static_cast<double>(square);
                        slot.first_extent = 0.0;
                        slot.second_extent = 0.0;
                        if (first_radius != 0.0) {
                            auto const root = std::sqrt(first_radius_squared - squared);
                            slot.first_extent = first_sign * root + first_radius_offset;
                        }
                        if (second_radius != 0.0) {
                            auto const root = std::sqrt(second_radius_squared - squared);
                            slot.second_extent = second_sign * root + second_radius_offset;
                        }
                        ++slot_count;
                    }
                    for (std::size_t index = 0; index != slot_count; ++index) {
                        auto& slot = slots[index];
                        auto position = start_frame.transform_point_xy(slot.rail);
                        if (first_radius != 0.0) {
                            auto const extent = static_cast<float>(slot.first_extent);
                            auto const first_product = start_frame.rows[0][2] * extent;
                            auto const x = position.x - first_product;
                            auto const second_product = start_frame.rows[1][2] * extent;
                            auto const y = position.y - second_product;
                            auto const third_product = start_frame.rows[2][2] * extent;
                            auto const z = position.z - third_product;
                            position = {.x = x, .y = y, .z = z};
                        }
                        slot.position = position;
                    }
                    engine::Matrix4x3rm<float> piece_frame;
                    if (piece_count >= 1) {
                        auto const step_length = segment_length / static_cast<double>(piece_count);
                        for (std::int32_t piece = 1;; ++piece) {
                            double distance = 0;
                            if (piece == piece_count) {
                                piece_frame = end_frame;
                                distance = end_distance;
                            } else {
                                auto const raw_distance = static_cast<double>(piece) * step_length + start_distance;
                                auto const exceeds = raw_distance > track_length;
                                auto const wrapped_length = (wraps && exceeds) ? track_length : 0.0;
                                distance = raw_distance - wrapped_length;
                                track->single_precision_frame_at_distance(TrackTrace::center, distance, world_space, piece_frame);
                            }
                            if (has_pick) {
                                edit_object->store_distance(distance);
                            }
                            if (slot_count != 0) {
                                draw_slot_lines(edit_object, piece_frame, slots.data(), slot_count, distance, first_tangent, second_tangent,
                                                first_radius, second_radius, segment_length);
                            }
                            if (piece == piece_count) {
                                break;
                            }
                        }
                    }
                    if (second_tangent != 0.0) {
                        engine::Matrix4x3rm<float> shear = engine::Matrix4x3rm<float>::identity();
                        shear.rows[2][0] = negated_second_shear;
                        piece_frame = end_frame * shear;
                        for (std::size_t index = 0; index != slot_count; ++index) {
                            auto& slot = slots[index];
                            auto const moved = piece_frame.transform_point_xy(slot.rail);
                            edit_object->add_line(&slot.position, &moved);
                        }
                        stack.push(piece_frame);
                        track_style->add_slot_edit_objects(&stack, slot_index);
                        stack.pop();
                    } else if (second_radius != 0.0 && slot_count != 0) {
                        for (std::size_t index = 0; index != slot_count; ++index) {
                            auto& slot = slots[index];
                            auto const moved = piece_frame.transform_point_xy(slot.rail);
                            auto const extent = static_cast<float>(slot.second_extent);
                            auto const first_product = end_frame.rows[0][2] * extent;
                            auto const x = moved.x - first_product;
                            auto const second_product = end_frame.rows[1][2] * extent;
                            auto const y = moved.y - second_product;
                            auto const third_product = end_frame.rows[2][2] * extent;
                            auto const z = moved.z - third_product;
                            engine::Vector3<float> const offset = {.x = x, .y = y, .z = z};
                            edit_object->add_line(&slot.position, &offset);
                        }
                    }
                    auto const weight = track_style->spine_weight(segment);
                    auto remainder = (segment_length - first_slope_extent) - second_slope_extent;
                    remainder = engine::propagating_maximum(remainder, 0.0);
                    auto const ratio = remainder / static_cast<double>(weight);
                    auto const repeat_count = engine::saturating_truncation(ratio + (ratio < 0.0 ? ROUNDING_TOWARD_ZERO : 0.5));
                    if (repeat_count >= 1) {
                        auto const repeat_length = remainder / static_cast<double>(repeat_count);
                        auto const repeat_start = first_slope_extent + start_distance;
                        for (std::int32_t repeat = 0; repeat != repeat_count; ++repeat) {
                            auto const middle = static_cast<float>(repeat) + 0.5f;
                            auto const raw_distance = static_cast<double>(middle) * repeat_length + repeat_start;
                            auto const exceeds = raw_distance > track_length;
                            auto const wrapped_length = (wraps && exceeds) ? track_length : 0.0;
                            auto const distance = raw_distance - wrapped_length;
                            track->single_precision_frame_at_distance(TrackTrace::center, distance, world_space, piece_frame);
                            if (has_pick) {
                                edit_object->store_distance(distance);
                            }
                            stack.push(piece_frame);
                            track_style->add_slot_edit_objects(&stack, slot_index);
                            stack.pop();
                        }
                    }
                }
            }
            edit_object->bind_pick(nullptr, 0, false, true, false);
            edit_object->pick.distance = 0.0;
            edit_object->new_draw_object_pending = false;
            edit_object->pick.depth_offset = 0.0f;
            if (has_flag) {
                edit_object->finish();
            }
        }
    }
    if (!is_editor_coaster) {
        auto* const supports_object = supports.get();
        auto const beam_bytes = supports_object->beams.size();
        first_object->set_color(style_settings.wireframe_color);
        SupportBeamFrames frames;
        if (static_cast<std::int32_t>(beam_bytes) >= 1) {
            for (std::uint64_t index = 0; index != static_cast<std::uint32_t>(beam_bytes); ++index) {
                auto const size = static_cast<std::uint64_t>(supports_object->beams.size());
                ASSERT_VECTOR_INDEX(index, size);
                first_object->draw_support_beam(supports_object->beams[index].get(), &frames);
            }
        }
        for (auto const& beam : supports_object->generated_beams) {
            first_object->draw_support_beam(beam.get(), &frames);
        }
    }
    first_object->finish();
}

std::int32_t NLCoaster::friction_bogie_count(CoasterStyle const& coaster_style) const {
    if (trains.empty()) {
        return static_cast<std::int32_t>(static_cast<std::uint32_t>(coaster_style.train_shape.typical_car_count) + 1);
    }
    return trains.front()->bogie_count;
}

void NLCoaster::refresh_intern() {
    if (!intern_refresh_pending) {
        return;
    }
    first_edit_object->release_draw_objects(false);
    second_edit_object->release_draw_objects(false);
    auto const track_count = static_cast<std::uint32_t>(tracks.size());
    if (static_cast<std::int32_t>(track_count) >= 1) {
        for (std::uint64_t index = 0; index != track_count; ++index) {
            ASSERT_VECTOR_INDEX(index, tracks.size());
            auto const track = tracks[index];
            track.assign_branch_frame_holder(nullptr);
        }
    }
    intern_refresh_pending = false;
}

namespace {
bool has_intersection_length(double tie_length, double brake_and_transport_length, double catwalk_length) {
    return !(tie_length <= 0 && brake_and_transport_length <= 0 && catwalk_length <= 0);
}

void append_record(std::vector<TrackAttachmentRecord>& records, CustomTrack const* track, Segment const* segment, double tie_length,
                   double brake_and_transport_length, double catwalk_length, double trace_distance) {
    records.push_back({
        .track = track,
        .segment = segment,
        .tie_intersection_length = tie_length,
        .brake_and_transport_intersection_length = brake_and_transport_length,
        .catwalk_intersection_length = catwalk_length,
        .trace_distance = trace_distance,
    });
}
}

void NLCoaster::update_train_rendered_objects() const {
    for (auto const& train : trains) {
        if (!train->on_track) {
            continue;
        }
        update_car_frames(*train);
        for (auto const& gear : train->gears) {
            gear->update_rendered_objects();
        }
        for (auto const& car : train->cars) {
            car->update_rendered_objects();
        }
    }
}

void NLCoaster::collect_track_attachment_records(std::vector<TrackAttachmentRecord>& records) const {
    records.clear();
    auto const track_count = static_cast<std::uint32_t>(tracks.size());
    if (static_cast<std::int32_t>(track_count) < 1) {
        return;
    }
    for (std::uint64_t track_index = 0; track_index != track_count; ++track_index) {
        ASSERT_VECTOR_INDEX(track_index, tracks.size());
        auto const* const custom_track = tracks[track_index].custom_track();
        if (custom_track == nullptr) {
            continue;
        }
        auto const point_count = custom_track->support_track_point_count();
        for (std::int32_t point_index = 0; point_index < point_count; ++point_index) {
            auto const* const point = custom_track->support_track_point(point_index);
            auto const* const attachment = point->rail_connector.get();
            if (attachment == nullptr || attachment->kind == 1) {
                continue;
            }
            auto const tie_length = attachment->placement.tie_intersection_length;
            auto const brake_and_transport_length = attachment->placement.brake_and_transport_intersection_length;
            auto const catwalk_length = attachment->placement.catwalk_intersection_length;
            if (!has_intersection_length(tie_length, brake_and_transport_length, catwalk_length)) {
                continue;
            }
            auto const coord = custom_track->step_coord_from_vertex_span_position(point->vertex_span_position);
            auto const* const segment = custom_track->segmentation.segment_at(coord);
            if (segment == nullptr) {
                continue;
            }
            auto const distance = custom_track->trace_distance(TrackTrace::center, coord);
            append_record(records, custom_track, segment, tie_length, brake_and_transport_length, catwalk_length, distance);
        }
        if (supports == nullptr) {
            continue;
        }
        auto const& attachments = supports->attachments;
        auto const attachment_count = attachments.size();
        for (std::uint64_t attachment_index = 0; attachment_index != attachment_count; ++attachment_index) {
            ASSERT_VECTOR_INDEX(attachment_index, attachments.size());
            auto const* const attachment = attachments[attachment_index].get();
            auto const tie_length = attachment->placement.tie_intersection_length;
            auto const brake_and_transport_length = attachment->placement.brake_and_transport_intersection_length;
            auto const catwalk_length = attachment->placement.catwalk_intersection_length;
            if (!has_intersection_length(tie_length, brake_and_transport_length, catwalk_length)) {
                continue;
            }
            if (attachment->owner_track != custom_track) {
                continue;
            }
            auto const coord = StepCoord{.value = attachment->track_position};
            auto const* const segment = custom_track->segmentation.segment_at(coord);
            if (segment == nullptr) {
                continue;
            }
            auto const distance = custom_track->trace_distance(TrackTrace::center, coord);
            append_record(records, custom_track, segment, tie_length, brake_and_transport_length, catwalk_length, distance);
        }
    }
}

namespace {
constexpr std::uint32_t refresh_changes_mask = 0x2040;

constexpr std::uint32_t track_changes_mask = 0xffff16bf;

constexpr std::uint32_t REBUILT_CHANGES = 0x2000;

constexpr std::uint32_t unfreeze_changes_flag = 0x2000;

constexpr std::uint32_t supports_changes_mask = 0xc000;

constexpr std::uint32_t SUPPORTS_RESET_CHANGES_MASK = 0xe000;

constexpr std::uint32_t trains_changes_mask = 0x480;

constexpr std::uint32_t BLOCKS_CHANGES = 0x800;
}

bool NLCoaster::track_selected(CustomTrack const& track) const {
    return !rebuilds_flagged_tracks_only || track.flagged_for_rebuild;
}

void NLCoaster::queue_compute_restrictions(NLCommand* command, engine::JobState& job_state, std::int32_t track_index) {
    if (command == nullptr || park == nullptr) {
        compute_restrictions(track_index, nullptr);
        return;
    }
    engine::IntrusivePointer<ComputeRestrictionsCommand> const created(new ComputeRestrictionsCommand(park, park->coaster_index(this), track_index));
    command->add_following(&job_state, created.get());
}

bool NLCoaster::rebuild(NLCommand* command) {
    engine::JobState job_state;
    auto result = (changes & refresh_changes_mask) != 0;
    auto const track_changes = changes & track_changes_mask;
    auto traces_rebuilt = false;
    if (track_changes == 0) {
        if (step_point_pos_and_length_update_only) {
            return result;
        }
    } else {
        auto const heartline = heartline_offset(style.get());
        auto const third_trace_offset = engine::Vector2<double>{0, style->train_shape.third_trace_height};
        auto const fourth_trace_offset = engine::Vector2<double>{0, style->train_shape.fourth_trace_height};
        auto const four_dimensional = style->four_dimensional;
        auto const custom_track_count = static_cast<std::uint32_t>(custom_tracks.size());
        if (static_cast<std::int32_t>(custom_track_count) >= 1) {
            for (std::uint64_t index = 0; index != custom_track_count; ++index) {
                if (!track_selected(*custom_tracks[index])) {
                    continue;
                }
                queue_compute_restrictions(command, job_state, static_cast<std::int32_t>(index));
            }
        }
        for (auto track = custom_tracks.begin(); track != custom_tracks.end(); ++track) {
            if (!track_selected(**track)) {
                continue;
            }
            (*track)->build_intervals();
            (*track)->compute_step_point_positions();
            (*track)->compute_cumulative_arc_length();
        }
        if (!rebuilds_flagged_tracks_only) {
            for (auto special_track = special_tracks.begin(); special_track != special_tracks.end(); ++special_track) {
                (*special_track)->compute_branch_step_point_positions();
                (*special_track)->compute_branch_cumulative_arc_lengths();
            }
        }
        traces_rebuilt = step_point_pos_and_length_update_only == 0;
        if (traces_rebuilt) {
            if (!rebuilds_flagged_tracks_only) {
                for (auto special_track = special_tracks.begin(); special_track != special_tracks.end(); ++special_track) {
                    (*special_track)->compute_branch_parallel_transports();
                    (*special_track)->build_branch_rolls();
                    (*special_track)->build_branch_traces(heartline, third_trace_offset, fourth_trace_offset);
                    (*special_track)->build_branch_sections();
                }
            }
            for (auto track = custom_tracks.begin(); track != custom_tracks.end(); ++track) {
                if (!track_selected(**track)) {
                    continue;
                }
                (*track)->compute_parallel_transport();
                (*track)->build_roll();
                if (four_dimensional) {
                    (*track)->build_four_dimensional_parameters();
                }
                (*track)->build_traces(true, true, true, heartline, third_trace_offset, fourth_trace_offset);
                (*track)->build_sections();
            }
            register_track_sections();
            for (auto track = custom_tracks.begin(); track != custom_tracks.end(); ++track) {
                if (!track_selected(**track)) {
                    continue;
                }
                auto const point_count = static_cast<std::uint32_t>((*track)->track_points.size());
                if (static_cast<std::int32_t>(point_count) < 1) {
                    continue;
                }
                for (std::uint32_t point_index = 0; point_index != point_count; ++point_index) {
                    (*track)->track_point(static_cast<std::int32_t>(point_index))->update_placement();
                }
            }
            track_speeds_computed = false;
            refined_track_speeds_computed = false;
            if ((changes & trains_changes_mask) != 0) {
                rebuild_trains((changes & 0x80) != 0, (changes & 0x400) != 0);
            }
        }
        changes = (changes & ~track_changes) | REBUILT_CHANGES;
        result = true;
        if (step_point_pos_and_length_update_only) {
            return result;
        }
    }
    auto const supports_changed = (changes & supports_changes_mask) != 0;
    if (supports_changed) {
        auto const footer_count = supports != nullptr ? static_cast<std::uint32_t>(supports->footer_nodes.size()) : 0u;
        auto current = changes;
        if (footer_count != 0) {
            changes = current | REBUILT_CHANGES;
            if (static_cast<std::int32_t>(footer_count) >= 1) {
                for (std::uint64_t index = 0; index != footer_count; ++index) {
                    auto& footer_nodes = supports->footer_nodes;
                    ASSERT_VECTOR_INDEX(index, footer_nodes.size());
                    footer_nodes[index]->update_placement();
                }
            }
            current = changes;
            result = true;
        }
        changes = current & ~0x8000;
        if ((current & 0x4000) != 0) {
            changes = (current & ~SUPPORTS_RESET_CHANGES_MASK) | REBUILT_CHANGES;
            result = true;
        }
    }
    if ((supports_changed || track_changes != 0) && step_point_pos_and_length_update_only == 0) {
        if (park != nullptr && supports != nullptr && park->terrain != nullptr) {
            auto* const terrain = park->terrain.get();
            if (supports->rebuild_prefab_parts(job_state, terrain)) {
                changes |= REBUILT_CHANGES;
                result = true;
            }
            if (supports->refresh_wood_magic(terrain)) {
                changes |= REBUILT_CHANGES;
                result = true;
            }
        }
    }
    if (traces_rebuilt || (changes & BLOCKS_CHANGES) != 0) {
        for (auto train = trains.begin(); train != trains.end(); ++train) {
            (*train)->remove_from_track();
        }
        if (block_system != nullptr) {
            for (auto const& node : block_system->nodes) {
                node->train_mask = 0;
                node->train_count = 0;
            }
        }
        rebuild_block_system();
        rebuild_stations();
        assign_trains_to_blocks(nullptr);
        validate_train_placement(nullptr);
        changes = (changes & ~BLOCKS_CHANGES) | REBUILT_CHANGES;
        result = true;
    }
    return result;
}

void NLCoaster::freeze(engine::JobState& job) {
    if (frozen) {
        return;
    }
    frozen = true;
    if (built) {
        refresh_intern();
        if (auto* const editor = editor_instance.get(); editor != nullptr) {
            editor->refresh_for_coaster(this);
        }
        rebuild(nullptr);
        intern->rebuild(&job);
    }
    if (tracks_changes) {
        changes |= REBUILT_CHANGES;
    }
}

void NLCoaster::build_train_edit_objects() {
    auto* const edit_object = second_edit_object.get();
    edit_object->reset();
    EditObjectMatrixStack stack(edit_object);
    stack.set_color(0xffffffff);
    if (!trains.empty()) {
        auto* const coaster_style = style.get();
        for (auto position = trains.begin(); position != trains.end(); ++position) {
            auto* const train = position->get();
            if (!train->on_track) {
                continue;
            }
            auto const gear_count = static_cast<std::uint64_t>(train->gears.size());
            if (static_cast<std::int32_t>(gear_count) >= 1) {
                for (std::uint32_t index = 0; index != static_cast<std::uint32_t>(gear_count); ++index) {
                    auto* const gear = train->gears[index].get();
                    if (gear->on_track) {
                        coaster_style->add_gear_edit_objects(&stack, gear, index, gear_count);
                    }
                }
            }
            auto const car_count = static_cast<std::uint64_t>(train->cars.size());
            if (static_cast<std::int32_t>(car_count) < 1) {
                continue;
            }
            for (std::uint64_t index = 0; index != static_cast<std::uint32_t>(car_count); ++index) {
                auto const current_count = static_cast<std::uint64_t>(train->cars.size());
                ASSERT_VECTOR_INDEX(index, current_count);
                auto* const car = train->cars[index].get();
                if (!car->on_track) {
                    continue;
                }
                stack.push_converted(car->frame);
                coaster_style->add_car_edit_objects(&stack, car, index, car_count);
                stack.pop();
            }
        }
    }
    edit_object->finish();
}

void NLCoaster::finish_freeze(engine::JobState& job) {
    if (built) {
        return;
    }
    built = true;
    if (frozen) {
        intern->rebuild(&job);
        return;
    }
    if (editor_instance != nullptr) {
        return;
    }
    if (step_point_pos_and_length_update_only) {
        return;
    }
    if (hide_wireframe) {
        return;
    }
    if ((changes & refresh_changes_mask) != 0) {
        changes &= ~refresh_changes_mask;
        build_track_edit_objects(false);
        build_train_edit_objects();
    }
    intern_refresh_pending = true;
}

void NLCoaster::unfreeze(engine::JobState& job) {
    if (!frozen) {
        return;
    }
    frozen = false;
    if (built) {
        intern->clear(&job);
    }
    if (tracks_changes) {
        changes |= unfreeze_changes_flag;
    }
}

void NLCoaster::unbuild() {
    if (!built) {
        return;
    }
    built = false;
    if (!frozen) {
        refresh_intern();
        return;
    }
    engine::JobState job_state;
    intern->clear(&job_state);
}

namespace {
constexpr auto MINIMUM_ADVANCE = 0.2;

constexpr auto COINCIDENCE_DISTANCE = 0.001;

constexpr auto MINIMUM_SPAN = 0x1p-22;
}

bool NLCoaster::compute_restrictions(std::int32_t track_index, ComputeRestrictionsCommand* command) {
    auto const custom_track_position = static_cast<std::size_t>(static_cast<std::int64_t>(track_index));
    ASSERT_VECTOR_INDEX(custom_track_position, custom_tracks.size());
    auto* const track = custom_tracks[custom_track_position].get();
    auto changed = false;
    if (track->previous_special_track != nullptr) {
        engine::Matrix4x3rm<double> frame;
        track->previous_special_track->next_connection_frame(track->previous_connection_index, frame);
        auto const& vertices = track->vertices;
        ASSERT(static_cast<std::int32_t>(vertices.size()) > 1);
        auto* const first = checked_vertex(vertices, 0);
        auto* const second = checked_vertex(vertices, 1);
        auto const px = frame.rows[0][3];
        auto const py = frame.rows[1][3];
        auto const pz = frame.rows[2][3];
        auto const first_matches = first->position.x == px && first->position.y == py && first->position.z == pz && first->weight == 1.0;
        if (!first_matches) {
            if (command != nullptr) {
                command->remember_vertex(*first, 0);
            }
            first->position = {.x = px, .y = py, .z = pz};
            first->weight = 1.0;
            changed = true;
        }
        auto const direction_x = frame.rows[0][2];
        auto const direction_y = frame.rows[1][2];
        auto const direction_z = frame.rows[2][2];
        auto const negated_y = -direction_y;
        auto anchor = py * negated_y;
        anchor = anchor - direction_x * px;
        anchor = anchor - direction_z * pz;
        auto reach = second->position.y * negated_y;
        reach = reach - direction_x * second->position.x;
        reach = reach - direction_z * second->position.z;
        auto const advance = engine::propagating_maximum(reach - anchor, MINIMUM_ADVANCE);
        auto const step_x = direction_x * advance;
        auto const moved_x = px - step_x;
        auto const step_y = direction_y * advance;
        auto const moved_y = py - step_y;
        auto const step_z = direction_z * advance;
        auto const moved_z = pz - step_z;
        auto const moved_distance = engine::length(second->position - engine::Vector3<double>{.x = moved_x, .y = moved_y, .z = moved_z});
        if (moved_distance > COINCIDENCE_DISTANCE || !(second->weight == 1.0)) {
            if (command != nullptr) {
                command->remember_vertex(*second, 1);
            }
            second->position = {.x = moved_x, .y = moved_y, .z = moved_z};
            changed = true;
        }
    }
    if (track->next_special_track != nullptr) {
        engine::Matrix4x3rm<double> frame;
        track->next_special_track->previous_connection_frame(track->next_connection_index, frame);
        auto const& vertices = track->vertices;
        auto const count = static_cast<std::int32_t>(vertices.size());
        ASSERT(count - 1 > 0);
        auto const last_index = static_cast<std::uint32_t>(count - 1);
        auto* const last = checked_vertex(vertices, last_index);
        auto* const before_last = checked_vertex(vertices, static_cast<std::uint32_t>(count - 2));
        auto const px = frame.rows[0][3];
        auto const py = frame.rows[1][3];
        auto const pz = frame.rows[2][3];
        auto const last_matches = last->position.x == px && last->position.y == py && last->position.z == pz && last->weight == 1.0;
        if (!last_matches) {
            if (command != nullptr) {
                command->remember_vertex(*last, static_cast<std::int32_t>(last_index));
            }
            last->position = {.x = px, .y = py, .z = pz};
            last->weight = 1.0;
            changed = true;
        }
        auto const direction = frame.rotate_vector({.x = 0.0, .y = 0.0, .z = 1.0});
        auto anchor = py * direction.y;
        anchor = direction.x * px + anchor;
        anchor = direction.z * pz + anchor;
        auto reach = direction.y * before_last->position.y;
        reach = direction.x * before_last->position.x + reach;
        reach = direction.z * before_last->position.z + reach;
        auto const advance = engine::propagating_maximum(reach - anchor, MINIMUM_ADVANCE);
        auto const step_x = direction.x * advance;
        auto const step_y = direction.y * advance;
        auto const step_z = direction.z * advance;
        auto const moved_x = px + step_x;
        auto const moved_y = py + step_y;
        auto const moved_z = pz + step_z;
        auto const moved_distance = engine::length(before_last->position - engine::Vector3<double>{.x = moved_x, .y = moved_y, .z = moved_z});
        if (moved_distance > COINCIDENCE_DISTANCE || !(before_last->weight == 1.0)) {
            if (command != nullptr) {
                command->remember_vertex(*before_last, static_cast<std::int32_t>(static_cast<std::uint32_t>(vertices.size()) - 2));
            }
            before_last->position = {.x = moved_x, .y = moved_y, .z = moved_z};
            changed = true;
        }
    }
    if (!track->has_free_strict_vertex()) {
        return changed;
    }
    auto const vertex_total = static_cast<std::int32_t>(track->vertices.size());
    if (vertex_total < 1) {
        return changed;
    }
    auto const total = static_cast<std::uint64_t>(static_cast<std::uint32_t>(vertex_total));
    std::uint32_t previous_offset = 0xffffffffu;
    std::uint32_t next_offset = 1;
    for (std::uint64_t index = 0; index != total; ++index, ++previous_offset, ++next_offset) {
        auto* const vertex = checked_vertex(track->vertices, index);
        if (!vertex->strict) {
            continue;
        }
        if (!track->is_free_vertex(static_cast<std::int32_t>(index))) {
            continue;
        }
        if (vertex_total == 1) {
            continue;
        }
        NLVertex* previous_anchor = nullptr;
        auto cursor = static_cast<std::uint32_t>(previous_offset);
        while (true) {
            auto const wrapped = track->wrapped_vertex_index(static_cast<std::int32_t>(cursor));
            if (wrapped == -1) {
                previous_anchor = nullptr;
                break;
            }
            previous_anchor = checked_vertex(track->vertices, static_cast<std::size_t>(static_cast<std::int64_t>(wrapped)));
            if (!previous_anchor->strict) {
                break;
            }
            auto const free = track->is_free_vertex(wrapped);
            --cursor;
            if (!free) {
                break;
            }
        }
        NLVertex* next_anchor = nullptr;
        auto skip = false;
        cursor = next_offset;
        while (true) {
            auto const wrapped = track->wrapped_vertex_index(static_cast<std::int32_t>(cursor));
            if (wrapped == -1) {
                skip = true;
                break;
            }
            next_anchor = checked_vertex(track->vertices, static_cast<std::size_t>(static_cast<std::int64_t>(wrapped)));
            if (!next_anchor->strict) {
                break;
            }
            auto const free = track->is_free_vertex(wrapped);
            ++cursor;
            if (!free) {
                break;
            }
        }
        if (skip || previous_anchor == nullptr) {
            continue;
        }
        auto const& before = previous_anchor->position;
        auto const& after = next_anchor->position;
        auto const span_x = after.x - before.x;
        auto const span_y = after.y - before.y;
        auto const span_z = after.z - before.z;
        auto const span = std::sqrt(span_x * span_x + span_y * span_y + span_z * span_z);
        if (span < MINIMUM_SPAN) {
            continue;
        }
        auto const& current = vertex->position;
        auto const before_distance = engine::length(before - current);
        auto const after_distance = engine::length(after - current);
        if (before_distance < MINIMUM_SPAN && after_distance < MINIMUM_SPAN) {
            continue;
        }
        auto const total_distance = before_distance + after_distance;
        auto const ratio = before_distance / total_distance;
        auto const complement = 1.0 - ratio;
        auto const before_x = before.x * complement;
        auto const before_y = before.y * complement;
        auto const before_z = before.z * complement;
        auto const after_x = after.x * ratio;
        auto const after_y = after.y * ratio;
        auto const after_z = after.z * ratio;
        auto const blended_x = after_x + before_x;
        auto const blended_y = after_y + before_y;
        auto const blended_z = after_z + before_z;
        auto const moved_distance = engine::length(engine::Vector3<double>{.x = blended_x, .y = blended_y, .z = blended_z} - current);
        if (!(moved_distance > COINCIDENCE_DISTANCE) && vertex->weight == 1.0) {
            continue;
        }
        if (command != nullptr) {
            command->remember_vertex(*vertex, static_cast<std::int32_t>(index));
        }
        vertex->position = {.x = blended_x, .y = blended_y, .z = blended_z};
        changed = true;
        vertex->weight = 1.0;
    }
    return changed;
}

namespace {
Track const* checked_track_entry(std::vector<Track> const& tracks, std::int64_t position) {
    ASSERT_VECTOR_INDEX(static_cast<std::size_t>(position), tracks.size());
    return &tracks[position];
}
}

void NLCoaster::assign_track_owners(TrackSegmentation const& segmentation, Track const* track) {
    for (auto* const segment : segmentation.segments) {
        segment->assign_owner(this, track);
    }
    for (auto* const section : segmentation.sections) {
        section->assign_owner(this, track);
    }
}

void NLCoaster::register_track_sections() {
    for (auto custom = custom_tracks.begin(); custom != custom_tracks.end(); ++custom) {
        (*custom)->detach_sections();
        auto* const track = custom->get();
        ASSERT(track != nullptr);
        auto const track_count = static_cast<std::int32_t>(tracks.size());
        ASSERT(track_count >= 1);
        auto const limit = static_cast<std::uint32_t>(track_count);
        std::uint32_t index = 0;
        for (; index != limit; ++index) {
            ASSERT_VECTOR_INDEX(index, tracks.size());
            if (tracks[index].custom_track() == track) {
                break;
            }
        }
        ASSERT(index != limit && static_cast<std::int32_t>(index) != -1);
        auto const* const entry = checked_track_entry(tracks, static_cast<std::int32_t>(index));
        auto& segmentation = track->segmentation;
        auto const segment_count = static_cast<std::int32_t>(segmentation.segments.size());
        if (segment_count >= 1) {
            for (std::uint32_t segment_index = 0; segment_index != static_cast<std::uint32_t>(segment_count); ++segment_index) {
                segmentation.segments[segment_index]->assign_owner(this, entry);
            }
        }
        auto const section_count = static_cast<std::int32_t>(segmentation.sections.size());
        if (section_count >= 1) {
            for (std::uint32_t section_index = 0; section_index != static_cast<std::uint32_t>(section_count); ++section_index) {
                segmentation.sections[section_index]->assign_owner(this, entry);
            }
        }
    }
    for (auto special = special_tracks.begin(); special != special_tracks.end(); ++special) {
        auto* const special_track = special->get();
        special_track->detach_branch_sections();
        auto const branch_count = static_cast<std::int32_t>(special_track->branch_tracks.size());
        if (branch_count < 1) {
            continue;
        }
        for (std::uint32_t branch_index = 0; branch_index != static_cast<std::uint32_t>(branch_count); ++branch_index) {
            auto& branches = special_track->branch_tracks;
            ASSERT_VECTOR_INDEX(branch_index, branches.size());
            auto const track_count = static_cast<std::int32_t>(tracks.size());
            ASSERT(track_count >= 1);
            auto* const branch = branches[branch_index].get();
            auto const limit = static_cast<std::uint32_t>(track_count);
            std::uint32_t index = 0;
            for (; index != limit; ++index) {
                ASSERT(tracks.size() != index);
                if (tracks[index].base_track == branch) {
                    break;
                }
            }
            ASSERT(index != limit && static_cast<std::int32_t>(index) != -1);
            auto const* const entry = checked_track_entry(tracks, static_cast<std::int32_t>(index));
            assign_track_owners(*entry->segmentation(), entry);
        }
    }
}

bool NLCoaster::selected_connection_vertices(std::int32_t* start_track_index, NLSpecialTrack** start_special_track, std::int32_t* start_index,
                                             std::int32_t* end_track_index, NLSpecialTrack** end_special_track, std::int32_t* end_index) const {
    std::int32_t start_track = -1;
    std::int32_t start_value = -1;
    std::int32_t end_track = -1;
    std::int32_t end_value = -1;
    std::int32_t single_track = -1;
    auto const custom_track_total = static_cast<std::int32_t>(custom_tracks.size());
    if (custom_track_total >= 1) {
        auto const total = static_cast<std::uint64_t>(static_cast<std::uint32_t>(custom_track_total));
        for (std::uint64_t index = 0; index != total; ++index) {
            ASSERT_VECTOR_INDEX(index, custom_tracks.size());
            auto* const track = custom_tracks[index].get();
            auto const vertex_total = static_cast<std::int32_t>(track->vertices.size());
            auto const last = vertex_total - 1;
            if (last < 0) {
                continue;
            }
            if (last == 0) {
                if (!checked_vertex(track->vertices, 0)->pick_selected(0)) {
                    continue;
                }
                if (track->closed_circuit) {
                    return false;
                }
                auto const allowed = track->previous_special_track == nullptr && single_track == -1;
                single_track = static_cast<std::int32_t>(index);
                if (!allowed) {
                    return false;
                }
                continue;
            }
            if (checked_vertex(track->vertices, 0)->pick_selected(0)) {
                if (track->closed_circuit) {
                    return false;
                }
                if (track->previous_special_track != nullptr || start_track != -1) {
                    return false;
                }
                start_value = 0;
                start_track = static_cast<std::int32_t>(index);
            }
            auto const vertex_count = static_cast<std::uint64_t>(static_cast<std::uint32_t>(track->vertices.size()));
            for (std::uint64_t vertex_index = 1; vertex_index != vertex_count; ++vertex_index) {
                if (!checked_vertex(track->vertices, vertex_index)->pick_selected(0)) {
                    continue;
                }
                if (track->closed_circuit) {
                    return false;
                }
                if (static_cast<std::uint64_t>(static_cast<std::uint32_t>(last)) != vertex_index) {
                    return false;
                }
                if (end_track != -1) {
                    return false;
                }
                end_track = static_cast<std::int32_t>(index);
                end_value = last;
                if (track->next_special_track != nullptr) {
                    return false;
                }
            }
        }
    }
    if (single_track != -1 && end_track != -1) {
        if (start_track != -1) {
            return false;
        }
        start_value = 0;
        start_track = single_track;
        single_track = -1;
    } else if (single_track != -1 && start_track != -1) {
        end_value = 0;
        end_track = single_track;
        single_track = -1;
    }
    NLSpecialTrack* start_special = nullptr;
    NLSpecialTrack* end_special = nullptr;
    auto const special_track_total = static_cast<std::int32_t>(special_tracks.size());
    if (special_track_total >= 1) {
        auto const total = static_cast<std::uint64_t>(static_cast<std::uint32_t>(special_track_total));
        for (std::uint64_t index = 0; index != total; ++index) {
            ASSERT_VECTOR_INDEX(index, special_tracks.size());
            auto* const special_track = special_tracks[index].get();
            for (auto const start_side : {true, false}) {
                auto const& connections = start_side ? special_track->previous_connections : special_track->next_connections;
                auto& special = start_side ? start_special : end_special;
                auto& value = start_side ? start_value : end_value;
                auto const connection_total = static_cast<std::int32_t>(connections.size());
                if (connection_total < 1) {
                    continue;
                }
                auto const connection_count = static_cast<std::uint64_t>(static_cast<std::uint32_t>(connection_total));
                for (std::uint64_t connection_index = 0; connection_index != connection_count; ++connection_index) {
                    ASSERT_VECTOR_INDEX(connection_index, connections.size());
                    auto const& connection = connections[connection_index];
                    if (!connection.connection_selected) {
                        continue;
                    }
                    if (special != nullptr || connection.track != nullptr) {
                        return false;
                    }
                    special = special_track;
                    value = static_cast<std::int32_t>(connection_index);
                }
            }
        }
    }
    if (single_track != -1 && end_track == -1 && end_special != nullptr) {
        start_value = 0;
        start_track = single_track;
        end_track = -1;
    } else if (single_track != -1 && start_track == -1 && start_special != nullptr) {
        end_value = 0;
        start_track = -1;
        end_track = single_track;
    }
    auto const start_set = start_track != -1;
    auto const start_special_set = start_special != nullptr;
    auto const end_special_set = end_special != nullptr;
    if (!start_set && !start_special_set) {
        return false;
    }
    if (end_track == -1 && !end_special_set) {
        return false;
    }
    if (start_set && start_special_set) {
        return false;
    }
    if (end_track != -1 && end_special_set) {
        return false;
    }
    if (start_special_set && end_special_set && start_special == end_special) {
        return false;
    }
    if (end_track != -1 && start_set && end_track == start_track) {
        if (static_cast<std::int32_t>(custom_track_at( end_track)->vertices.size()) < 4) {
            return false;
        }
    }
    if (end_special_set && start_set) {
        auto const* const track = custom_track_at( start_track);
        auto const needed = 1 + (track->next_special_track != nullptr ? 1 : 0);
        if (needed > static_cast<std::int32_t>(track->vertices.size())) {
            return false;
        }
    } else if (end_track != -1 && start_special_set) {
        auto const* const track = custom_track_at( end_track);
        auto const needed = 1 + (track->previous_special_track != nullptr ? 1 : 0);
        if (needed > static_cast<std::int32_t>(track->vertices.size())) {
            return false;
        }
    }
    if (start_track_index != nullptr) {
        *start_track_index = start_track;
    }
    if (start_special_track != nullptr) {
        *start_special_track = start_special;
    }
    if (start_index != nullptr) {
        *start_index = start_value;
    }
    if (end_track_index != nullptr) {
        *end_track_index = end_track;
    }
    if (end_special_track != nullptr) {
        *end_special_track = end_special;
    }
    if (end_index != nullptr) {
        *end_index = end_value;
    }
    return true;
}

CustomTrack* NLCoaster::selected_standard_track_end_vertex() const {
    auto const track_total = static_cast<std::int32_t>(custom_tracks.size());
    if (track_total < 1) {
        return nullptr;
    }
    auto const total = static_cast<std::uint64_t>(static_cast<std::uint32_t>(track_total));
    CustomTrack* found = nullptr;
    for (std::uint64_t index = 0; index != total; ++index) {
        ASSERT_VECTOR_INDEX(index, custom_tracks.size());
        auto* const track = custom_tracks[index].get();
        if (track->next_special_track != nullptr) {
            continue;
        }
        auto const vertex_total = static_cast<std::int32_t>(track->vertices.size());
        if (vertex_total < 1) {
            continue;
        }
        auto* const vertex = checked_vertex(track->vertices, static_cast<std::uint32_t>(vertex_total - 1));
        if (!vertex->pick_selected(0)) {
            continue;
        }
        if (found != nullptr) {
            return nullptr;
        }
        found = track;
    }
    return found;
}

NLVertex* NLCoaster::selected_vertex(bool* several) const {
    NLVertex* found = nullptr;
    for (auto track_pointer = custom_tracks.begin(); track_pointer != custom_tracks.end(); ++track_pointer) {
        auto* const track = track_pointer->get();
        auto const vertex_total = static_cast<std::int32_t>(track->vertices.size());
        if (vertex_total < 1) {
            continue;
        }
        auto const total = static_cast<std::uint64_t>(static_cast<std::uint32_t>(vertex_total));
        for (std::uint64_t index = 0; index != total; ++index) {
            auto* const vertex = checked_vertex(track->vertices, index);
            if (!vertex->pick_selected(0)) {
                continue;
            }
            if (found != nullptr) {
                if (several != nullptr) {
                    *several = true;
                }
                return nullptr;
            }
            found = vertex;
        }
    }
    if (several != nullptr) {
        *several = false;
    }
    return found;
}

namespace {
constexpr std::uint32_t operating_mode_changed = 0x3000;

constexpr std::uint32_t HEARTLINE_CHANGED = 0x2020;

constexpr std::uint32_t style_settings_changed = 0x2000;

constexpr std::uint32_t style_applied_changes = 0x2080;
}

void NLCoaster::set_name(std::string const& name) {
    this->name() = name;
}

void NLCoaster::set_style_name(std::string const& style) {
    style_name() = style;
}

void NLCoaster::set_style_settings(CoasterStyleSettings const& settings) {
    auto& target = style_settings;
    target.text = settings.text;
    target.path.assign(settings.path);
    if (&target != &settings) {
        target.entries.assign(settings.entries.begin(), settings.entries.end());
    }
    target.car_color = settings.car_color;
    target.seat_color = settings.seat_color;
    target.harness_color = settings.harness_color;
    target.gear_color = settings.gear_color;
    target.chassis_color = settings.chassis_color;
    target.accent_color = settings.accent_color;
    target.second_accent_color = settings.second_accent_color;
    target.nylon_color = settings.nylon_color;
    target.second_wheel_color = settings.second_wheel_color;
    target.floor_color = settings.floor_color;
    target.color_set_mask = settings.color_set_mask;
    target.wireframe_color = settings.wireframe_color;
    target.rail_color = settings.rail_color;
    target.tie_color = settings.tie_color;
    target.main_color = settings.main_color;
    target.support_color = settings.support_color;
    target.tunnel_color = settings.tunnel_color;
    target.handrails_color = settings.handrails_color;
    target.catwalk_color = settings.catwalk_color;
    target.internal_color = settings.internal_color;
    target.light_color = settings.light_color;
    target.spine_color_scheme = settings.spine_color_scheme;
    target.no_paint = settings.no_paint;
    target.no_paint_metal = settings.no_paint_metal;
    target.wear_type = settings.wear_type;
    target.rail_type = settings.rail_type;
    if (auto* const style = this->style.get(); style != nullptr && style->track_style != nullptr) {
        target.no_paint_metal = style->track_style->core.no_paint_metal;
    }
    if (tracks_changes) {
        changes |= style_settings_changed;
    }
}

void NLCoaster::set_hide_wireframe(bool hidden) {
    hide_wireframe = hidden;
}

void NLCoaster::set_operating_mode(OperatingMode mode) {
    if (operating_mode == mode) {
        return;
    }
    operating_mode = mode;
    if (tracks_changes) {
        changes |= operating_mode_changed;
    }
}

void NLCoaster::set_heartline_offset_source(HeartlineOffsetSource source) {
    if (heartline_offset_source == source) {
        return;
    }
    heartline_offset_source = source;
    if (tracks_changes) {
        changes |= HEARTLINE_CHANGED;
    }
}

void NLCoaster::set_custom_heartline_offset(std::array<double, 2> const& offset) {
    if (offset[0] == custom_heartline_offset.x && offset[1] == custom_heartline_offset.y) {
        return;
    }
    custom_heartline_offset = {offset[0], offset[1]};
    if (heartline_offset_source == HeartlineOffsetSource::custom && tracks_changes) {
        changes |= HEARTLINE_CHANGED;
    }
}

void NLCoaster::set_friction_model_type(FrictionModelType type) {
    if (friction_model_type == type) {
        return;
    }
    friction_model_type = type;
    update_friction_model();
}

void NLCoaster::set_custom_friction(double constant, double quadratic) {
    auto const new_constant = engine::non_negative(constant);
    auto const constant_differs = new_constant != custom_friction_constant;
    if (constant_differs) {
        custom_friction_constant = new_constant;
    }
    auto const new_quadratic = engine::non_negative(quadratic);
    auto const quadratic_differs = new_quadratic != custom_friction_quadratic;
    if (quadratic_differs) {
        custom_friction_quadratic = new_quadratic;
    }
    if (constant_differs || quadratic_differs) {
        update_friction_model();
    }
}

void NLCoaster::get_custom_friction(double& constant, double& quadratic) const {
    constant = custom_friction_constant;
    quadratic = custom_friction_quadratic;
}

void NLCoaster::set_scripts(ScriptCollection const& scripts) {
    script_collection.assign(scripts);
}

void NLCoaster::set_train_setup(TrainSetup const& setup, bool unidentified) {
    auto& target = train_setup();
    target.assign(setup);
    for (auto index = static_cast<std::size_t>(target.train_count); index < target.trains.size(); ++index) {
        target.trains[index].reset();
    }
    if (unidentified && tracks_changes) {
        changes |= 0x2400;
    }
}

void NLCoaster::apply_style(engine::JobState& job, NLCommand* preceding, CoasterStyleId style_id) {
    if (style->style_id == style_id) {
        return;
    }
    auto const previous = std::move(style);
    style = find_coaster_style(style_id, true);
    style->ensure_loading_completed();
    for (auto special_track = special_tracks.begin(); special_track != special_tracks.end(); ++special_track) {
        (*special_track)->apply_style(&job, preceding, previous.get(), style.get());
    }
    if (tracks_changes) {
        changes |= style_applied_changes;
    }
}

std::int32_t NLCoaster::station_index(StationStateMachine const* machine) const {
    std::int32_t index = 0;
    for (auto const& station : stations) {
        if (station.state_machine == machine) {
            return index;
        }
        ++index;
    }
    return -1;
}

void NLCoaster::handle_crash() {
    if (!running) {
        return;
    }
    if (auto* const runner = script_runner; runner != nullptr) {
        for (auto& state : script_states) {
            runner->release_state(state);
        }
        script_states.clear();
        script_runner = nullptr;
    }
    if (block_system != nullptr) {
        for (auto const& node : block_system->nodes) {
            node->deactivate();
        }
    }
    for (auto index = static_cast<std::uint64_t>(trains.size()) + 1; index > 1; --index) {
        auto const train_index = static_cast<std::uint32_t>(index - 2);
        ASSERT_VECTOR_INDEX(train_index, trains.size());
        auto* const train = trains[train_index].get();
        if (train->on_track) {
            train->stop_running();
        }
    }
    auto const track_count = static_cast<std::uint32_t>(tracks.size());
    for (std::uint64_t index = 0; index != track_count; ++index) {
        ASSERT_VECTOR_INDEX(index, tracks.size());
        for (auto* section : tracks[index].segmentation()->sections) {
            section->release_device_sounds();
        }
    }
    for (auto index = static_cast<std::uint64_t>(special_tracks.size()) + 1; index > 1; --index) {
        auto const special_track_index = static_cast<std::uint32_t>(index - 2);
        ASSERT_VECTOR_INDEX(special_track_index, special_tracks.size());
        special_tracks[special_track_index]->release_sounds();
    }
    running = false;
    block_mode = BlockMode::off;
    if (block_reset_pending) {
        auto const first_train_length = trains.empty() ? 0.0 : trains[0]->length;
        if (block_system != nullptr) {
            for (auto const& node : block_system->nodes) {
                node->reset_ranges(first_train_length);
            }
            for (auto const& node : block_system->nodes) {
                node->clear_block_extension();
            }
        }
        for (auto* node : block_nodes) {
            node->propagate_block_extension();
        }
        block_reset_pending = false;
    }
    message_log_owner->messages.errors.clear();
    message_log_owner->messages.warnings.clear();
}

std::int32_t NLCoaster::index_of_base_track(BaseTrack const* base_track) const {
    std::int32_t index = 0;
    for (auto track = tracks.begin(); track != tracks.end(); ++track) {
        if (track->base_track == base_track) {
            return index;
        }
        ++index;
    }
    return -1;
}

std::int32_t NLCoaster::find_track_index(Track const* track) const {
    return index_of_base_track(track->base_track);
}

std::int32_t NLCoaster::next_track_index(std::int32_t index) const {
    if (index == -1) {
        return -1;
    }
    auto const position = static_cast<std::int64_t>(index);
    ASSERT_VECTOR_INDEX(static_cast<std::size_t>(position), tracks.size());
    auto* const base_track = tracks[position].base_track;
    BaseTrack const* next = nullptr;
    if (base_track != nullptr) {
        next = base_track->next_base_track();
    }
    return index_of_base_track(next);
}

std::int32_t NLCoaster::previous_track_index(std::int32_t index) const {
    if (index == -1) {
        return -1;
    }
    auto const position = static_cast<std::int64_t>(index);
    ASSERT_VECTOR_INDEX(static_cast<std::size_t>(position), tracks.size());
    auto* const base_track = tracks[position].base_track;
    BaseTrack const* previous = nullptr;
    if (base_track != nullptr) {
        previous = base_track->previous_base_track();
    }
    return index_of_base_track(previous);
}

void NLCoaster::compute_refined_track_speeds() {
    if (!track_speeds_computed) {
        track_speeds_computed = true;
        for (auto track = tracks.begin(); track != tracks.end(); ++track) {
            track->base_track->propagate_step_point_speeds_from_rest();
        }
        auto const track_count = tracks.size();
        for (std::size_t round = 0; round != track_count;) {
            if (tracks.empty()) {
                break;
            }
            std::uint32_t any_changed = 0;
            for (auto track = tracks.begin(); track != tracks.end(); ++track) {
                any_changed = static_cast<std::uint32_t>(track->base_track->propagate_continued_step_point_speeds()) | any_changed;
            }
            ++round;
            if ((any_changed & 1) == 0) {
                break;
            }
        }
    } else if (refined_track_speeds_computed) {
        return;
    }
    refined_track_speeds_computed = true;
    for (auto track = tracks.begin(); track != tracks.end(); ++track) {
        track->base_track->reset_step_point_ride_times();
    }
    if (tracks.empty()) {
        return;
    }
    for (;;) {
        if (tracks.empty()) {
            return;
        }
        std::uint32_t any_changed = 0;
        for (auto track = tracks.begin(); track != tracks.end(); ++track) {
            any_changed = static_cast<std::uint32_t>(track->base_track->propagate_step_point_ride_times()) | any_changed;
        }
        if ((any_changed & 1) == 0) {
            return;
        }
    }
}

namespace {
constexpr auto SAMPLING_FRACTION = 0.3;

constexpr auto SECTION_SAMPLING_FRACTION = 0.25;

constexpr auto DEGREES_PER_RADIAN = 0x1.ca5dc1a63c1f8p5;

constexpr auto STEEP_PITCH = -10.0;
}

void NLCoaster::measure_track_extremes(CoasterTrackSummary* summary) {
    SpeedSampleProducer speed_producer;
    CurvatureSampleProducer curvature_producer;
    MaximumSpeedConsumer speed_consumer;
    AccelerationExtentsConsumer extents_consumer;
    compute_track_speeds();
    auto const track_count = static_cast<std::uint32_t>(tracks.size());
    double maximum_speed = 0;
    if (static_cast<std::int32_t>(track_count) >= 1) {
        for (std::size_t index = 0; index != track_count; ++index) {
            ASSERT_VECTOR_INDEX(index, tracks.size());
            auto const* const track = tracks.data() +index;
            visit_track_samples(SAMPLING_FRACTION, track, &speed_producer, &speed_consumer);
            visit_track_samples(SAMPLING_FRACTION, track, &curvature_producer, &extents_consumer);
        }
        maximum_speed = speed_consumer.maximum;
    }
    summary->maximum_speed = maximum_speed;
    summary->sample_extents = {extents_consumer.minimum_lateral, extents_consumer.minimum_vertical, extents_consumer.upper_marker,
                               extents_consumer.maximum_lateral, extents_consumer.maximum_vertical, extents_consumer.lower_marker};
}

void NLCoaster::measure_track_summary(CoasterTrackSummary* summary) {
    CoasterTrackSummary measured{};
    measure_track_extremes(&measured);
    auto const* const park = this->park;
    Terrain const* const terrain = park != nullptr ? park->terrain.get() : nullptr;
    auto const track_count = static_cast<std::uint32_t>(tracks.size());
    double total_section_length = 0;
    double lowest_height = FLT_MAX;
    double highest_height = -FLT_MAX;
    double driven_section_length = 0;
    double maximum_clearance = 0;
    double maximum_drop = 0;
    if (static_cast<std::int32_t>(track_count) >= 1) {
        for (std::size_t index = 0; index != track_count; ++index) {
            ASSERT_VECTOR_INDEX(index, tracks.size());
            auto const* const track = tracks.data() +index;
            auto const closed = track->is_closed_circuit();
            auto previous_frame = engine::Matrix4x3rm<double>::identity();
            auto track_length = track->trace_length(TrackTrace::center);
            auto sample_count = segment_count(SegmentRounding::nearest, track_length, SECTION_SAMPLING_FRACTION);
            bool in_steep_section = false;
            double steep_start_height = 0;
            auto const sample = [&](std::int32_t sample_index, std::int32_t samples) {
                auto const position = segment_boundary_position(sample_index, samples, track_length, track_length, 0.0, track_length);
                engine::Matrix4x3rm<double> frame;
                track->frame_at_distance(TrackTrace::center, position, true, frame);
                auto const height = frame.rows[1][3];
                float terrain_height;
                if (terrain != nullptr) {
                    engine::Vector3<float> point{.x = static_cast<float>(frame.rows[0][3]), .y = 0.0f, .z = static_cast<float>(frame.rows[2][3])};
                    engine::Vector3<float> normal;
                    terrain->height_and_normal_at(point, normal, false);
                    terrain_height = point.y;
                } else {
                    terrain_height = static_cast<float>(height);
                }
                auto const clearance = height - static_cast<double>(terrain_height);
                maximum_clearance = maximum_clearance < clearance ? clearance : maximum_clearance;
                highest_height = height < highest_height ? highest_height : height;
                lowest_height = lowest_height < height ? lowest_height : height;
                auto const horizontal_squared = frame.rows[0][2] * frame.rows[0][2] + frame.rows[2][2] * frame.rows[2][2];
                auto const pitch = std::atan2(-frame.rows[1][2], std::sqrt(horizontal_squared)) * DEGREES_PER_RADIAN;
                bool steep;
                if (in_steep_section) {
                    steep = !(pitch >= STEEP_PITCH);
                } else {
                    steep = pitch <= STEEP_PITCH;
                }
                if (steep) {
                    auto const start_height = in_steep_section ? steep_start_height : height;
                    auto const drop = start_height - height;
                    maximum_drop = maximum_drop < drop ? drop : maximum_drop;
                    in_steep_section = true;
                    steep_start_height = start_height;
                } else {
                    in_steep_section = false;
                }
                previous_frame = frame;
            };
            if (sample_count >= 0) {
                for (std::int32_t sample_index = 0;;) {
                    sample(sample_index, sample_count);
                    ++sample_index;
                    if (sample_count + 1 == sample_index) {
                        break;
                    }
                }
            }
            if (closed != 0) {
                track_length = track->trace_length(TrackTrace::center);
                sample_count = segment_count(SegmentRounding::nearest, track_length, SECTION_SAMPLING_FRACTION);
                if (sample_count >= 0) {
                    for (std::int32_t sample_index = 0;;) {
                        sample(sample_index, sample_count);
                        ++sample_index;
                        if (sample_count + 1 == sample_index) {
                            break;
                        }
                    }
                }
            }
            auto const& sections = track->segmentation()->sections;
            for (auto* const section : sections) {
                auto const length = section->SectionOrSegment::length(TrackTrace::center);
                auto const counted = section->settings.type == SectionType::storage ? -0.0 : length;
                driven_section_length = driven_section_length + counted;
                total_section_length = total_section_length + length;
            }
        }
    }
    if (total_section_length > 0 && !(highest_height == -FLT_MAX) && !(lowest_height == FLT_MAX)) {
        summary->highest_height = highest_height;
        summary->total_section_length = total_section_length;
        summary->driven_section_length = driven_section_length;
        summary->lowest_height = lowest_height;
        auto const height_range = highest_height - lowest_height;
        summary->maximum_clearance = maximum_clearance;
        summary->maximum_drop = maximum_drop;
        summary->maximum_speed = measured.maximum_speed;
        summary->height_range = height_range;
        summary->sample_extents = measured.sample_extents;
        return;
    }
    *summary = {};
}

namespace {
constexpr std::int32_t MINIMUM_SEGMENT_COUNT = 3;
}

void NLCoaster::add_track_tube_edit_object(EditObject* edit_object, Track* track, TubeSplineColorGenerator* visitor, std::int32_t point_count,
                                           double spacing, float radius) {
    EditorRingStrip strip(radius, point_count);
    auto const length = track->trace_length(TrackTrace::heartline);
    auto const has_angle_colors = visitor->has_angle_colors();
    if (!(length >= 0x1.8p-21)) {
        return;
    }
    auto const ratio = length / spacing;
    auto const rounding_offset = !(ratio >= 0.0) ? -0x1.ffffffffffffcp-2 : 0.5;
    auto const rounded = static_cast<std::int32_t>(ratio + rounding_offset);
    auto const segment_count = rounded > MINIMUM_SEGMENT_COUNT ? rounded : MINIMUM_SEGMENT_COUNT;
    if (track->pick_object() != nullptr) {
        edit_object->bind_pick(track->pick_object(), 0, false, false, false);
    } else {
        edit_object->bind_pick(nullptr, 0, false, true, false);
        edit_object->pick.distance = 0.0;
        edit_object->pick.depth_offset = 0.0f;
        edit_object->new_draw_object_pending = false;
    }
    auto const step = length / static_cast<double>(segment_count);
    engine::Matrix4x3rm<float> frame;
    auto const place_ring = [&](std::int32_t index) {
        auto const position = segment_boundary_position(index, segment_count, length, length, 0.0, length);
        track->single_precision_frame_at_distance(TrackTrace::heartline, position, true, frame);
        edit_object->pick.distance = position;
        strip.transform_points(&frame);
        return position;
    };
    auto const sample_color = [&](double position, double angle) {
        return visitor->color(this, track, &frame, length, position, step, angle);
    };
    if (static_cast<std::uint32_t>(has_angle_colors) != 0) {
        auto const first_position = place_ring(0);
        strip.set_color(sample_color(first_position, 0.0));
        strip.advance();
        for (std::int32_t index = 1;; ++index) {
            auto const position = place_ring(index);
            strip.set_color(sample_color(position, 0.0));
            strip.add_triangles(edit_object);
            if (index < segment_count) {
                strip.advance();
            }
            if (index == segment_count) {
                return;
            }
        }
    }
    if (point_count > 0) {
        for (std::int32_t index = 0;; ++index) {
            auto const position = place_ring(index);
            for (std::int32_t point = 0; point < point_count; ++point) {
                auto const angle = point < strip.point_count ? strip.angles[static_cast<std::size_t>(point)] : 0.0f;
                strip.set_point_color(point, sample_color(position, static_cast<double>(angle)));
            }
            if (index != 0) {
                strip.add_triangles(edit_object);
            }
            if (index < segment_count) {
                strip.advance();
            }
            if (index == segment_count) {
                return;
            }
        }
    }
    place_ring(0);
    strip.advance();
    for (std::int32_t index = 1;; ++index) {
        place_ring(index);
        strip.add_triangles(edit_object);
        if (index < segment_count) {
            strip.advance();
        }
        if (index == segment_count) {
            return;
        }
    }
}

bool NLCoaster::validate_unique_names() {
    std::string message;
    auto valid = true;
    auto const track_count = static_cast<std::uint32_t>(tracks.size());
    if (static_cast<std::int32_t>(track_count) >= 1) {
        auto const signed_track_count = static_cast<std::int64_t>(static_cast<std::int32_t>(track_count));
        for (std::uint64_t track_index = 0; track_index != track_count; ++track_index) {
            ASSERT_VECTOR_INDEX(track_index, tracks.size());
            auto* const segmentation = tracks[track_index].segmentation();
            auto const section_count = static_cast<std::uint32_t>(segmentation->sections.size());
            if (static_cast<std::int32_t>(section_count) < 1) {
                continue;
            }
            for (std::uint64_t section_index = 0; section_index != section_count; ++section_index) {
                auto* const section = segmentation->sections.data()[section_index];
                auto const& name = section->section_settings()->name();
                if (name.empty()) {
                    continue;
                }
                for (auto other_track_index = static_cast<std::int64_t>(track_index); other_track_index < signed_track_count; ++other_track_index) {
                    ASSERT_VECTOR_INDEX(static_cast<std::uint64_t>(other_track_index), tracks.size());
                    auto* const other_segmentation = tracks[other_track_index].segmentation();
                    auto const other_section_count = static_cast<std::uint32_t>(other_segmentation->sections.size());
                    if (static_cast<std::int32_t>(other_section_count) < 1) {
                        continue;
                    }
                    for (std::uint64_t other_section_index = 0; other_section_index != other_section_count; ++other_section_index) {
                        auto* const other_section = other_segmentation->sections.data()[other_section_index];
                        if (other_section == section) {
                            continue;
                        }
                        if (name != other_section->section_settings()->name()) {
                            continue;
                        }
                        message.assign("Multiple sections with the same name '");
                        message.append(name);
                        message.append("' detected");
                        message_log_owner->messages.add_error(message.c_str());
                        valid = false;
                    }
                }
            }
        }
    }
    auto const special_track_count = static_cast<std::uint32_t>(special_tracks.size());
    if (static_cast<std::int32_t>(special_track_count) >= 1) {
        auto const signed_special_track_count = static_cast<std::int64_t>(static_cast<std::int32_t>(special_track_count));
        std::uint64_t index = 0;
        while (index != special_track_count) {
            ASSERT_VECTOR_INDEX(index, special_tracks.size());
            auto* const special_track = special_tracks[index].get();
            auto const& name = special_track->name();
            ++index;
            if (name.empty() || static_cast<std::int64_t>(index) >= signed_special_track_count) {
                continue;
            }
            for (auto other_index = index; other_index != special_track_count; ++other_index) {
                ASSERT_VECTOR_INDEX(other_index, special_tracks.size());
                if (name != special_tracks[other_index]->name()) {
                    continue;
                }
                message.assign("Multiple special tracks with the same name '");
                message.append(name);
                message.append("' detected");
                message_log_owner->messages.add_error(message.c_str());
                valid = false;
            }
        }
    }
    return valid;
}

bool NLCoaster::move_train(NLTrain& train, double distance) const {
    train.next_position = train.position;
    move_position(distance, train.next_position, TrackTrace::center, false, nullptr);
    auto const half_length = train.half_length;
    NLTrackPos probe;
    train.swept_ranges.clear();
    if (!(distance > 0)) {
        probe = train.position;
        auto const front_moved = move_position(half_length, probe, TrackTrace::backbone, false, &train.swept_ranges);
        probe = train.next_position;
        auto const rear_moved = move_position(-half_length, probe, TrackTrace::backbone, false, &train.swept_ranges);
        auto const connected = track_ranges_between(train.next_position, train.position, false, train.swept_ranges);
        return connected && rear_moved && front_moved;
    }
    probe = train.next_position;
    auto const front_moved = move_position(half_length, probe, TrackTrace::backbone, false, &train.swept_ranges);
    probe = train.position;
    auto const rear_moved = move_position(-half_length, probe, TrackTrace::backbone, false, &train.swept_ranges);
    auto const connected = track_ranges_between(train.position, train.next_position, false, train.swept_ranges);
    return connected && rear_moved && front_moved;
}

void NLCoaster::set_several(bool* several, bool value) {
    if (several != nullptr) {
        *several = value;
    }
}

Track const& NLCoaster::checked_track(std::uint64_t index) const {
    ASSERT_VECTOR_INDEX(index, tracks.size());
    return tracks[index];
}

NLSection* NLCoaster::selected_segment_section() const {
    auto const track_total = static_cast<std::int32_t>(tracks.size());
    if (track_total < 1) {
        return nullptr;
    }
    auto const total = static_cast<std::uint64_t>(static_cast<std::uint32_t>(track_total));
    NLSection const* found = nullptr;
    for (std::uint64_t index = 0; index != total; ++index) {
        auto const* const segmentation = checked_track(index).segmentation();
        for (auto* const* cursor = segmentation->segments.data(); cursor != segmentation->segments.data() + segmentation->segments.size(); ++cursor) {
            auto const* const segment = *cursor;
            if (!segment->selected) {
                continue;
            }
            auto const* const section = segment->section;
            if (found == nullptr) {
                found = section;
                continue;
            }
            if (section != found) {
                return nullptr;
            }
        }
    }
    return const_cast<NLSection*>(found);
}

bool NLCoaster::section_selected(NLSection const* section) const {
    auto const track_total = static_cast<std::int32_t>(tracks.size());
    if (track_total < 1) {
        return false;
    }
    auto const total = static_cast<std::uint64_t>(static_cast<std::uint32_t>(track_total));
    for (std::uint64_t index = 0; index != total; ++index) {
        auto const* const segmentation = checked_track(index).segmentation();
        for (auto* const* cursor = segmentation->segments.data(); cursor != segmentation->segments.data() + segmentation->segments.size(); ++cursor) {
            if (!(*cursor)->selected) {
                continue;
            }
            if ((*cursor)->section == section) {
                return true;
            }
        }
    }
    return false;
}

bool NLCoaster::segment_pick_selected(PickObject const* pick, std::int64_t index) const {
    auto const track_total = static_cast<std::int32_t>(tracks.size());
    if (track_total < 1) {
        return false;
    }
    auto const total = static_cast<std::uint64_t>(static_cast<std::uint32_t>(track_total));
    for (std::uint64_t track_index = 0; track_index != total; ++track_index) {
        auto const& track = checked_track(track_index);
        if (static_cast<void const*>(track.pick_object()) != static_cast<void const*>(pick)) {
            continue;
        }
        auto const* const segmentation = track.segmentation();
        for (auto* const* cursor = segmentation->segments.data(); cursor != segmentation->segments.data() + segmentation->segments.size(); ++cursor) {
            auto const* const segment = *cursor;
            if (segment->selected && segment->pick_index == index) {
                return true;
            }
        }
    }
    return false;
}

Segment* NLCoaster::selected_segment(bool* several) const {
    auto const track_total = static_cast<std::int32_t>(tracks.size());
    Segment* found = nullptr;
    if (track_total >= 1) {
        auto const total = static_cast<std::uint64_t>(static_cast<std::uint32_t>(track_total));
        for (std::uint64_t index = 0; index != total; ++index) {
            auto const* const segmentation = checked_track(index).segmentation();
            for (auto* const* cursor = segmentation->segments.data(); cursor != segmentation->segments.data() + segmentation->segments.size(); ++cursor) {
                auto* const segment = *cursor;
                if (!segment->selected) {
                    continue;
                }
                if (found != nullptr) {
                    set_several(several, true);
                    return nullptr;
                }
                found = segment;
            }
        }
    }
    set_several(several, false);
    return found;
}

bool NLCoaster::selected_vertex_range(std::int32_t* track_index, std::int32_t* first_selected_vertex, std::int32_t* last_selected_vertex) const {
    auto const track_total = static_cast<std::int32_t>(custom_tracks.size());
    if (track_total < 1) {
        return false;
    }
    auto const total = static_cast<std::uint64_t>(static_cast<std::uint32_t>(track_total));
    auto matched = false;
    std::int32_t first_selected = -1;
    std::int32_t last_selected = -1;
    std::int32_t matched_track = -1;
    for (std::uint64_t index = 0; index != total; ++index) {
        ASSERT_VECTOR_INDEX(index, custom_tracks.size());
        std::int32_t track_first_selected;
        std::int32_t track_last_selected;
        if (!custom_tracks[index]->selected_vertex_range(&track_first_selected, &track_last_selected)) {
            continue;
        }
        if (matched) {
            return false;
        }
        first_selected = track_first_selected;
        last_selected = track_last_selected;
        matched = true;
        matched_track = static_cast<std::int32_t>(index);
    }
    if (!matched) {
        return false;
    }
    *track_index = matched_track;
    *first_selected_vertex = first_selected;
    *last_selected_vertex = last_selected;
    return true;
}

EditorSelectedPick NLCoaster::selected_pick_object() const {
    QuerySelectedSupportPickObjectIterator iterator;
    iterator.coaster = const_cast<NLCoaster*>(this);
    auto* const park = this->park;
    if (park == nullptr) {
        return {};
    }
    park->apply_visitor(PickVisitMode::every_pick, &iterator);
    return {.object = iterator.object, .several = iterator.several};
}

double NLCoaster::optimize_roll_point_angle(Track const* track, CustomTrack const* custom_track, RollPoint* roll_point, double step, double minimum,
                                            double maximum, double* angle_out, bool* vertical_out, double* acceleration_out) {
    auto const position = roll_point->vertex_span_position;
    *angle_out = roll_point->angle_in_degrees;
    *vertical_out = roll_point->vertical;
    engine::Matrix4x3rm<double> frame;
    auto acceleration = track->lateral_acceleration_at(custom_track, &frame, custom_track->step_coord_from_vertex_span_position(position)).x;
    if (acceleration_out != nullptr) {
        *acceleration_out = acceleration;
    }
    auto const apply_roll_change = [&] {
        std::uint32_t const roll_changes = 8;
        add_changes(roll_changes);
        rebuild(nullptr);
    };
    if (minimum <= maximum) {
        for (;;) {
            engine::Matrix4x3rm<double> rotated = frame;
            rotated.rows[0][3] = 0.0;
            rotated.rows[1][3] = 0.0;
            rotated.rows[2][3] = 0.0;
            rotated.rotate_locally_around_z(engine::radians(minimum));
            auto const rolled = roll_angle(rotated, VerticalTolerance::degrees_15);
            auto const hundredths = rolled.angle * 57.29577951308232 * 100.0;
            auto const rounded = engine::round_to_integer(hundredths);
            roll_point->vertical = rolled.vertical;
            roll_point->angle_in_degrees = static_cast<double>(rounded) / 100.0;
            apply_roll_change();
            engine::Matrix4x3rm<double> candidate_frame;
            auto const candidate =
                track->lateral_acceleration_at(custom_track, &candidate_frame, custom_track->step_coord_from_vertex_span_position(position)).x;
            if (std::fabs(candidate) < std::fabs(acceleration)) {
                *angle_out = roll_point->angle_in_degrees;
                *vertical_out = roll_point->vertical;
                acceleration = candidate;
            }
            minimum = minimum + step;
            if (!(minimum <= maximum)) {
                break;
            }
        }
    }
    roll_point->vertical = *vertical_out;
    roll_point->angle_in_degrees = *angle_out;
    apply_roll_change();
    return acceleration;
}

void NLCoaster::recenter_element_data(ElementTrackData& data) const {
    auto* vertex = data.vertices.data();
    auto* const end = vertex + data.vertices.size();
    if (vertex == end) {
        return;
    }
    auto lower_x = static_cast<float>(vertex->position.x);
    auto lower_y = static_cast<float>(vertex->position.y);
    auto lower_z = static_cast<float>(vertex->position.z);
    auto upper_x = lower_x;
    auto upper_y = lower_y;
    auto upper_z = lower_z;
    for (++vertex; vertex != end; ++vertex) {
        auto const x = vertex->position.x;
        auto const y = vertex->position.y;
        auto const z = vertex->position.z;
        auto const converted_x = static_cast<float>(x);
        auto const converted_y = static_cast<float>(y);
        auto const converted_z = static_cast<float>(z);
        if (static_cast<double>(lower_x) > x) {
            lower_x = converted_x;
        }
        if (static_cast<double>(lower_y) > y) {
            lower_y = converted_y;
        }
        if (x > static_cast<double>(upper_x)) {
            upper_x = converted_x;
        }
        if (y > static_cast<double>(upper_y)) {
            upper_y = converted_y;
        }
        if (z < static_cast<double>(lower_z)) {
            lower_z = converted_z;
        }
        if (z > static_cast<double>(upper_z)) {
            upper_z = converted_z;
        }
    }
    engine::AxisAlignedBoundingBox box;
    box.set_from_minimum_and_maximum({.x = lower_x, .y = lower_y, .z = lower_z}, {.x = upper_x, .y = upper_y, .z = upper_z});
    auto const lowest_y = box.center.y - box.half_extents.y;
    auto const height = style->above_terrain_vertex_height;
    auto const shift_x = 0.0 - static_cast<double>(box.center.x);
    auto const shift_y = height - static_cast<double>(lowest_y);
    auto const shift_z = 0.0 - static_cast<double>(box.center.z);
    auto const& first = data.vertices.front();
    auto const origin_x = shift_x + first.position.x;
    auto const origin_y = shift_y + first.position.y;
    auto const origin_z = shift_z + first.position.z;
    for (auto& each : data.vertices) {
        each.position.x = origin_x + each.position.x;
        each.position.y = origin_y + each.position.y;
        each.position.z = origin_z + each.position.z;
    }
}

bool NLCoaster::name(std::string* path) {
    if (!built) {
        return false;
    }
    if (name().empty()) {
        return false;
    }
    path->assign("coaster/");
    path->append(escape_entity_name_component(name()));
    return true;
}

BlockNode* NLCoaster::block_node(std::uint32_t section) const {
    if (block_system == nullptr) {
        return nullptr;
    }
    return block_system->block_of_section(section);
}

BlockNode* NLCoaster::scripted_block_node(std::uint32_t section) const {
    auto* node = block_node(section);
    if (node == nullptr || !node->has_block) {
        return nullptr;
    }
    return node;
}

std::int32_t NLCoaster::special_track_index_with_name(std::string const& name) const {
    auto const size = special_tracks.size();
    if (static_cast<std::int32_t>(size) < 1) {
        return -1;
    }
    auto const total = static_cast<std::uint32_t>(size);
    for (std::size_t position = 0; position != total; ++position) {
        ASSERT(position != size);
        if (special_tracks[position]->name() == name) {
            return static_cast<std::int32_t>(position);
        }
    }
    return -1;
}

NLSpecialTrack* NLCoaster::special_track_in(std::int32_t index) const {
    auto const size = special_tracks.size();
    if (index < 0 || index >= static_cast<std::int32_t>(size)) {
        return nullptr;
    }
    auto const position = std::size_t{static_cast<std::uint32_t>(index)};
    ASSERT_VECTOR_INDEX(position, size);
    return special_tracks[position].get();
}

bool NLCoaster::manual_switching_possible() const {
    if (emergency_stop || !running) {
        return false;
    }
    if (block_mode != BlockMode::manual && block_mode != BlockMode::full_manual) {
        return false;
    }
    return !paused;
}

bool NLCoaster::has_track(std::int32_t index) const {
    return index >= 0 && index < static_cast<std::int32_t>(tracks.size());
}

NLTrain* NLCoaster::train_in(std::int32_t index) const {
    if (index < 0 || index >= static_cast<std::int32_t>(trains.size())) {
        return nullptr;
    }
    return const_cast<NLTrain*>(train_pointer_at(static_cast<std::uint32_t>(index)));
}

std::int32_t NLCoaster::index_of_custom_track(void const* track) const {
    if (track == nullptr) {
        return -1;
    }
    std::int32_t index = 0;
    for (auto position = custom_tracks.begin(); position != custom_tracks.end(); ++position, ++index) {
        if (position->get() == track) {
            return index;
        }
    }
    return -1;
}

bool NLCoaster::has_trains() const {
    return static_cast<std::int32_t>(trains.size()) >= 1;
}

bool NLCoaster::contains_track_index(std::vector<std::int32_t> const& indices, std::int32_t index) {
    return std::find(indices.begin(), indices.end(), index) != indices.end();
}

bool NLCoaster::station_switch_of_train(NLTrain const* train) const {
    auto const track_count = static_cast<std::int32_t>(tracks.size());
    if (track_count < 1) {
        return false;
    }
    auto const count = static_cast<std::uint32_t>(tracks.size());
    for (std::uint64_t index = 0; index != count; ++index) {
        ASSERT_VECTOR_INDEX(index, tracks.size());
        for (auto* const section : tracks[index].segmentation()->sections) {
            auto const* const overlapping = section->most_overlapping_train;
            if (overlapping == nullptr || overlapping->train != train) {
                continue;
            }
            if (section->settings.type != SectionType::station) {
                continue;
            }
            return section->settings.right_entrance;
        }
    }
    return false;
}

char const* NLCoaster::full_manual_blocker() const {
    if (paused) {
        return "Pause is activated";
    }
    if (emergency_stop) {
        return "Emergency Stop is activated";
    }
    if (!running) {
        return "Coaster needs to be reset";
    }
    if (block_mode != BlockMode::full_manual) {
        return "Coaster needs to be in Full Manual Mode";
    }
    return nullptr;
}

void NLCoaster::restart_scripts(engine::JobState* job, void* runner) {
    if (scripts_restart_requested) {
        scripts_restart_requested = false;
    }
    if (running) {
        if (script_runner != nullptr && !script_states.empty()) {
            auto first_message = true;
            for (auto const& entry : script_states) {
                auto* const script = entry.get();
                if (!script_runner->script_needs_restart(script)) {
                    continue;
                }
                script_runner->run_mode = ScriptRunMode::exit;
                if (first_message) {
                    engine::log_notice("Waiting for scripts to finish...\n");
                }
                if (script_runner->run_pending(script, false)) {
                    do {
                        engine::log_notice("Waiting for scripts to finish...\n");
                    } while (script_runner->run_pending(script, false));
                }
                first_message = false;
                script_runner->run_mode = ScriptRunMode::next_frame;
            }
        }
        handle_crash();
    }
    start(job, static_cast<ScriptRunner*>(runner));
    if (running) {
        for (auto const& entry : script_states) {
            static_cast<ScriptRunner*>(runner)->run_pending(entry.get(), false);
        }
    }
}

void NLCoaster::collect_other_section_names(NLSection const* excluded, std::vector<std::string>* names) const {
    names->clear();
    auto const track_count = static_cast<std::int32_t>(tracks.size());
    for (std::uint32_t track_index = 0; track_count >= 1 && track_index != static_cast<std::uint32_t>(track_count); ++track_index) {
        ASSERT_VECTOR_INDEX(track_index, tracks.size());
        auto const& sections = tracks[track_index].segmentation()->sections;
        for (auto const* const section : sections) {
            if (section == excluded || section->settings.type == SectionType::track) {
                continue;
            }
            names->push_back(section->settings.name());
        }
    }
}

void NLCoaster::refresh_support_option_flags() {
    auto* const supports = this->supports.get();
    if (supports == nullptr) {
        return;
    }
    if (!supports->options.style_defaults_pending) {
        return;
    }
    if (style == nullptr) {
        return;
    }
    auto const unrestricted = style->style_id != CoasterStyleId::rmc && style->style_id != CoasterStyleId::rmc_launch;
    supports->options.left_handrails = unrestricted;
    supports->options.right_handrails = unrestricted;
    supports->options.left_catwalks = unrestricted;
    supports->options.right_catwalks = unrestricted;
    supports->options.style_defaults_pending = false;
}

std::int32_t NLCoaster::special_track_index(NLSpecialTrack const* special_track) const {
    if (special_track == nullptr) {
        return -1;
    }
    std::int32_t index = 0;
    for (auto const& candidate : special_tracks) {
        if (candidate.get() == special_track) {
            return index;
        }
        ++index;
    }
    return -1;
}

void NLCoaster::collect_selected_rail_connectors(std::vector<Support*>& selected) const {
    auto const track_count = static_cast<std::int32_t>(custom_tracks.size());
    if (track_count < 1) {
        return;
    }
    for (std::uint64_t track_index = 0; track_index != static_cast<std::uint32_t>(track_count); ++track_index) {
        ASSERT_VECTOR_INDEX(track_index, custom_tracks.size());
        auto* const track = custom_tracks[track_index].get();
        auto const point_count = track->support_track_point_count();
        if (point_count < 1) {
            continue;
        }
        for (std::int32_t point_index = 0; point_index != point_count; ++point_index) {
            auto* const connector = track->support_track_point(point_index)->rail_connector.get();
            if (connector->selected) {
                selected.push_back(connector);
            }
        }
    }
}

engine::Vector2<double> NLCoaster::heartline_offset(CoasterStyle const* coaster_style, HeartlineOffsetSource source, engine::Vector2<double> const& custom_offset) {
    if (source == HeartlineOffsetSource::custom) {
        return custom_offset;
    }
    if (source == HeartlineOffsetSource::style_heartline) {
        return coaster_style->train_shape.heartline_offset;
    }
    return {};
}

engine::Vector2<double> NLCoaster::heartline_offset(CoasterStyle const* coaster_style) const {
    return heartline_offset(coaster_style, heartline_offset_source, custom_heartline_offset);
}

namespace {
bool section_named(NLSection const& section, std::string const& name) {
    return section.section_settings()->name() == name;
}

bool section_name_taken(std::vector<Track> const& tracks, std::string const& name) {
    auto taken = false;
    auto const count = tracks.size();
    for (std::size_t index = 0; index < count; ++index) {
        auto const& track = tracks[index];
        auto const* const custom = track.custom_track();
        if (custom != nullptr) {
            taken |= section_named(custom->segment_section_part().section, name);
            auto const point_count = static_cast<std::int32_t>(custom->track_points.size());
            if (point_count >= 1 && !taken) {
                for (std::int32_t point_index = 0; point_index < point_count && !taken; ++point_index) {
                    auto* const separator = custom->track_point(point_index)->as_section_separator_point();
                    if (separator != nullptr) {
                        taken |= section_named(separator->section, name);
                    }
                }
            }
        }
        if (taken) {
            return true;
        }
        auto const& sections = track.segmentation()->sections;
        auto const section_count = static_cast<std::int32_t>(sections.size());
        for (std::int32_t section_index = 0; section_index < section_count && !taken; ++section_index) {
            taken |= section_named(*sections[section_index], name);
        }
        if (taken) {
            return true;
        }
    }
    return false;
}
}

std::string NLCoaster::unnamed_section_name() {
    std::string name;
    std::vector<Track> tracks;
    collect_tracks(tracks);
    for (std::int32_t number = 1;; ++number) {
        engine::format_text(name, "Unnamed Section %d", number);
        if (tracks.size() == 0 || !section_name_taken(tracks, name)) {
            break;
        }
    }
    return name;
}

void NLCoaster::visit_track_samples(double step_fraction, Track const* track, NLCoaster::CombSplineGenerator* producer, TrackSampleConsumer* consumer) const {
    auto const track_length = track->trace_length(TrackTrace::heartline);
    auto const count = segment_count(SegmentRounding::nearest, track_length, step_fraction);
    if (count == 0 || count < 0) {
        return;
    }
    auto const step_length = track_length / static_cast<double>(count);
    auto const start_distance = step_length * 0.0;
    engine::Matrix4x3rm<double> current;
    track->frame_at_distance(TrackTrace::heartline, start_distance, true, current);
    auto previous = current;
    auto const closed = track->is_closed_circuit();
    auto const clamped_count = count < 1 ? count : 1;
    auto const next_scale = closed ? 1.0 : static_cast<double>(clamped_count);
    auto current_distance = step_length * next_scale;
    engine::Matrix4x3rm<double> next;
    track->frame_at_distance(TrackTrace::heartline, current_distance, true, next);
    TrackSampleValues values;
    values = producer->produce(track, &previous, &current, &next, track_length, start_distance, step_length);
    consumer->consume(&values, &current);
    for (std::int32_t index = 1;;) {
        previous = current;
        current = next;
        auto const following = index + 1;
        double next_distance;
        if (!track->is_closed_circuit()) {
            next_distance = step_length * static_cast<double>(count < following ? count : following);
        } else if (index >= count) {
            next_distance = step_length;
        } else {
            next_distance = step_length * static_cast<double>(following);
        }
        track->frame_at_distance(TrackTrace::heartline, next_distance, true, next);
        values = producer->produce(track, &previous, &current, &next, track_length, current_distance, step_length);
        consumer->consume(&values, &current);
        index = following;
        current_distance = next_distance;
        if (following == count + 1) {
            return;
        }
    }
}

Segment* NLCoaster::last_segment_of_previous_track(Track const* track) const {
    if (track->is_movable_branch()) {
        return nullptr;
    }
    auto const previous_index = previous_track_index(find_track_index(track));
    if (previous_index == -1) {
        return nullptr;
    }
    auto const* const previous_track = &track_at(previous_index);
    if (previous_track->is_movable_branch()) {
        return nullptr;
    }
    auto const& segments = previous_track->segmentation()->segments;
    if (segments.begin() == segments.end()) {
        return nullptr;
    }
    return *(segments.end() - 1);
}

Segment* NLCoaster::first_segment_of_next_track(Track const* track) const {
    if (track->is_movable_branch()) {
        return nullptr;
    }
    auto const next_index = next_track_index(find_track_index(track));
    if (next_index == -1) {
        return nullptr;
    }
    auto const* const next_track = &track_at(next_index);
    if (next_track->is_movable_branch()) {
        return nullptr;
    }
    auto const& segments = next_track->segmentation()->segments;
    if (segments.begin() == segments.end()) {
        return nullptr;
    }
    return *segments.begin();
}

void NLCoaster::collect_options(OptionNames* options) const {
    options->has_chain_lift = false;
    auto const track_count = static_cast<std::int32_t>(tracks.size());
    if (track_count >= 1) {
        for (std::uint64_t index = 0; index != static_cast<std::uint32_t>(track_count); ++index) {
            ASSERT_VECTOR_INDEX(index, tracks.size());
            for (auto* const section : tracks[index].segmentation()->sections) {
                if (section == nullptr || section->settings.type != SectionType::lift) {
                    continue;
                }
                if (section->is_chain_lift()) {
                    options->has_chain_lift = true;
                }
            }
        }
    }
    options->names.clear();
    for (auto const& name : style_option_names) {
        options->add_unique(name.c_str());
    }
    if (options->has_chain_lift) {
        options->add_unique("_has_chain_lift");
    }
}

void NLCoaster::compute_track_speeds() {
    if (track_speeds_computed) {
        return;
    }
    track_speeds_computed = true;
    for (auto track = tracks.begin(); track != tracks.end(); ++track) {
        track->base_track->propagate_step_point_speeds_from_rest();
    }
    auto const track_count = tracks.size();
    for (std::size_t round = 0; round != track_count;) {
        if (tracks.empty()) {
            return;
        }
        std::uint32_t any_changed = 0;
        for (auto track = tracks.begin(); track != tracks.end(); ++track) {
            any_changed = static_cast<std::uint32_t>(track->base_track->propagate_continued_step_point_speeds()) | any_changed;
        }
        ++round;
        if ((any_changed & 1) == 0) {
            return;
        }
    }
}
}
