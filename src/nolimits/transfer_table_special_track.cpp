#include "nolimits/transfer_table_special_track.hpp"

#include "engine/allege.hpp"
#include "engine/game_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "engine/moving_object.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/branch_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_commands.hpp"
#include "nolimits/coaster_intern.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/coaster_style_settings.hpp"
#include "nolimits/command.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/motion_profile.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_write_chunks.hpp"
#include "nolimits/scripted_transfer_block_node.hpp"
#include "nolimits/section.hpp"
#include "nolimits/segment_section_part.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_connection.hpp"
#include "nolimits/special_track_parameters.hpp"
#include "nolimits/support_free_nodes.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/switch_sound_slot.hpp"
#include "nolimits/switch_sounds.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_trigger_listener.hpp"
#include "nolimits/train.hpp"
#include "nolimits/transfer_block_node.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nolimits {
bool TransferTableSpecialTrack::state_selected() const {
    return state_one_selected || state_zero_selected;
}

NLSection& TransferTableSpecialTrack::first_branch_section() {
    auto& branches = branch_tracks;
    ASSERT_VECTOR_INDEX(0, branches.size());
    return branches[0]->segment_section_part().section;
}

void TransferTableSpecialTrack::force_brake_section_settings(SectionSettings* settings) const {
    settings->type = SectionType::brake;
    settings->brake_mode = BrakeMode::block;
    settings->extra_block_length = 0;
}

namespace {
constexpr std::int32_t TILT_TABLE_STATE_COUNT = 2;

constexpr std::int32_t DEFAULT_TABLE_STATE_COUNT = 3;

constexpr std::uint32_t TRANSFER_TABLE_MINIMUM_LANES = 2;
}

bool TransferTableSpecialTrack::table_occupied() const {
    if (table_branch == -1) {
        return false;
    }
    auto const* const table_track = track_at(table_branch);
    auto const& coaster = *owner_coaster;
    auto const train_count = static_cast<std::int32_t>(coaster.trains.size());
    for (std::int32_t train_index = 0; train_index < train_count; ++train_index) {
        auto const& train = *coaster.train_pointer_at(static_cast<std::uint32_t>(train_index));
        if (!train.on_track) {
            continue;
        }
        for (auto const& range : train.occupied_ranges) {
            if (range.track.base_track == table_track) {
                return true;
            }
        }
    }
    return false;
}

bool TransferTableSpecialTrack::switches_instantly() const {
    if (transfer_mode != SpecialTrackType::tilt_track || !switches_when_empty) {
        return false;
    }
    return !table_occupied();
}

void TransferTableSpecialTrack::update_selection() {
    auto const target = target_state;
    auto const last_state = state_count() - 1;
    state_one_selected = target_state != 0;
    state_zero_selected = target != last_state;
    if (target == last_state && target_state == 0) {
        return;
    }
    if (table_branch == -1) {
        return;
    }
    auto const* const table_track = track_at(table_branch);
    auto const& coaster = *owner_coaster;
    auto const train_count = static_cast<std::int32_t>(coaster.trains.size());
    for (std::int32_t train_index = 0; train_index < train_count; ++train_index) {
        auto const& train = *coaster.train_pointer_at(static_cast<std::uint32_t>(train_index));
        if (!train.on_track) {
            continue;
        }
        auto previous_outside = false;
        auto previous_inside = false;
        for (auto const& range : train.occupied_ranges) {
            auto const inside = range.track.base_track == table_track;
            if (inside ? previous_outside : previous_inside) {
                state_one_selected = false;
                state_zero_selected = false;
                return;
            }
            previous_outside = !inside;
            previous_inside = inside;
        }
    }
}

std::int32_t TransferTableSpecialTrack::state_count() const {
    return table_state_count;
}

std::int32_t TransferTableSpecialTrack::entry_state() const {
    return configured_entry_state;
}

std::int32_t TransferTableSpecialTrack::exit_state() const {
    if (transfer_mode != SpecialTrackType::tilt_track || table_state_count < 1) {
        return configured_entry_state;
    }
    return (configured_entry_state + 1) % table_state_count;
}

void TransferTableSpecialTrack::update_eased_position() {
    auto const current_position = position;
    auto const time = switch_time;
    auto const ramp_limit = transfer_mode == SpecialTrackType::tilt_track ? 10.0f : 1.0f;
    auto const half_time = time * 0.5f;
    auto const ramp_time = half_time > ramp_limit ? ramp_limit : half_time;
    auto const whole = std::floor(current_position);
    auto const fraction = current_position - whole;
    auto const eased = jerk_limited_position(static_cast<double>(time), 1.0, static_cast<double>(ramp_time), static_cast<double>(fraction * time));
    eased_position = static_cast<float>(eased + static_cast<double>(whole));
}

void TransferTableSpecialTrack::apply_state() {
    if (table_branch == -1 || branch_tracks.empty()) {
        finish_state_change();
        return;
    }
    auto& table_track = *branch_tracks[table_branch];
    if (transfer_mode == SpecialTrackType::tilt_track) {
        table_track.local_frame.set_rotation_around_x(-engine::radians(drop_angle) * static_cast<double>(eased_position));
    } else {
        auto const lane = static_cast<float>(table_state_count - 1) * -0.5f + eased_position;
        auto const offset = static_cast<float>(lane_spacing * static_cast<double>(lane));
        table_track.local_frame.rows = {{{1, 0, 0, static_cast<double>(offset)}, {0, 1, 0, 0}, {0, 0, 1, 0}}};
    }
    disconnect_branch(table_branch);
    auto const current_state = state;
    if (current_state == -1) {
        finish_state_change();
        return;
    }
    if (!switched_links) {
        link_table_track(table_branch, current_state);
        finish_state_change();
        return;
    }
    if (auto const previous = previous_connections[current_state].branch; previous != -1) {
        connect_branches(previous, table_branch);
    }
    if (auto const next = next_connections[state].branch; next != -1) {
        connect_branches(table_branch, next);
    }
    finish_state_change();
}

SpecialTrackParameters& TransferTableSpecialTrack::parameters() {
    return table_parameters;
}

TransferTableSpecialTrack::TransferTableSpecialTrack(SpecialTrackType type, char const* name) : NLSpecialTrack(name), transfer_mode(type) {
    switch_time = 15.0f;
    speed = 0.06666667f;
    table_state_count = type == SpecialTrackType::tilt_track ? TILT_TABLE_STATE_COUNT : DEFAULT_TABLE_STATE_COUNT;
}

bool TransferTableSpecialTrack::resize_connections(std::int32_t socket_count, std::int32_t plug_count) {
    if (socket_count != plug_count) {
        return false;
    }
    if (static_cast<std::uint32_t>(socket_count) - TRANSFER_TABLE_MINIMUM_LANES > 0x1e) {
        return false;
    }
    if (transfer_mode == SpecialTrackType::tilt_track) {
        socket_count = TILT_TABLE_STATE_COUNT;
    }
    table_state_count = socket_count;
    return NLSpecialTrack::resize_connections(socket_count, socket_count);
}

void TransferTableSpecialTrack::set_settings(TransferTableSettings const& settings) {
    auto const requested_table_length = settings.table_length;
    auto const requested_lane_spacing = settings.lane_spacing;
    auto const new_wait_before_drop = settings.wait_before_drop;
    auto const new_wait_after_drop = settings.wait_after_drop;
    auto const new_drop_angle = settings.drop_angle;
    auto const plug_count = static_cast<std::int32_t>(settings.plug_count);
    auto const transfer_count = static_cast<std::int32_t>(settings.transfer_count);
    auto const new_display_structure = settings.display_structure;
    auto* const owner = owner_coaster;
    auto* const style = owner != nullptr ? owner->style.get() : nullptr;
    auto const old_table_length = table_length;
    auto const old_lane_spacing = lane_spacing;
    auto const old_drop_angle = drop_angle;
    auto const old_state_count = table_state_count;
    auto const old_entry_state = configured_entry_state;
    auto const upper_limited_plugs = plug_count < 32 ? plug_count : 32;
    auto const limited_plugs = upper_limited_plugs > 2 ? upper_limited_plugs : 2;
    auto const mode = transfer_mode;
    auto const new_state_count = mode == SpecialTrackType::tilt_track ? 2 : limited_plugs;
    auto const last_state = new_state_count - 1;
    auto const upper_limited_transfers = transfer_count < last_state ? transfer_count : last_state;
    auto const limited_transfers = transfer_count > 0 ? upper_limited_transfers : 0;
    auto const upper_limited_spacing = requested_lane_spacing < 20.0 ? requested_lane_spacing : 20.0;
    auto const new_lane_spacing = requested_lane_spacing > 0.0 ? upper_limited_spacing : 0.0;
    auto const upper_limited_length = requested_table_length < 100.0 ? requested_table_length : 100.0;
    auto const new_table_length = requested_table_length > 1.0 ? upper_limited_length : 1.0;
    auto const new_entry_state = mode == SpecialTrackType::tilt_track ? 0 : limited_transfers;
    table_length = new_table_length;
    lane_spacing = new_lane_spacing;
    wait_before_drop = new_wait_before_drop;
    wait_after_drop = new_wait_after_drop;
    drop_angle = new_drop_angle;
    table_state_count = new_state_count;
    configured_entry_state = new_entry_state;
    display_structure = new_display_structure;
    switches_when_empty = false;
    if (mode == SpecialTrackType::tilt_track) {
        if (new_drop_angle <= -360.0 || new_drop_angle >= 360.0) {
            if (std::fmod(std::fabs(new_drop_angle), 360.0) <= 0x1p-22) {
                switches_when_empty = true;
            }
        }
    }
    auto const changed = new_table_length != old_table_length || new_drop_angle != old_drop_angle || new_lane_spacing != old_lane_spacing ||
                         new_entry_state != old_entry_state || new_state_count != old_state_count;
    if (changed && style != nullptr) {
        this->refresh_for_style(style);
    }
    auto* const current_owner = owner_coaster;
    if (current_owner != nullptr) {
        std::uint32_t const changes = 2;
        current_owner->add_changes(changes);
    }
}

void TransferTableSpecialTrack::apply_style(engine::JobState* job, NLCommand* preceding, CoasterStyle const* previous_style,
                                              CoasterStyle const* style) {
    apply_style_change_offset(job, preceding, previous_style, style);
    if (style != nullptr) {
        refresh_for_style(style);
    }
}

void TransferTableSpecialTrack::update_sound_positions(bool forced) {
    if (!forced) {
        return;
    }
    update_branch_device_sound_positions();
    if (branch_tracks.empty()) {
        return;
    }
    auto* const branch = branch_tracks.front().get();
    engine::Matrix4x3rm<double> frame;
    if (sound_slots[0].sounds != nullptr) {
        branch->matrix_at(TrackTrace::center, StepCoord{}, true, frame);
        sound_slots[0].sounds->place(frame);
    }
    if (sound_slots[1].sounds == nullptr) {
        return;
    }
    branch->matrix_at(TrackTrace::center, branch->upper_step_coord(), true, frame);
    sound_slots[1].sounds->place(frame);
}

void TransferTableSpecialTrack::update_branch_hosted_objects() {
    NLSpecialTrack::update_branch_hosted_objects();
    if (transfer_mode != SpecialTrackType::tilt_track) {
        return;
    }
    auto* const object = tilt_table_object.get();
    if (object == nullptr || table_branch == -1) {
        return;
    }
    auto const* const branch = branch_tracks[table_branch].get();
    engine::Matrix4x3rm<float> branch_frame;
    engine::convert(branch->local_frame, branch_frame);
    engine::Matrix4x3rm<float> track_frame;
    engine::convert(frame, track_frame);
    auto const combined = track_frame * branch_frame;
    static_cast<engine::MovingObject*>(object)->set_local_frame(&combined);
    object->update_hierarchy(true, false, 0);
}

TransferTableSpecialTrack const* TransferTableSpecialTrack::as_transfer_table_special_track() const {
    return this;
}

SpecialTrackType TransferTableSpecialTrack::special_track_type() const {
    return transfer_mode;
}

char const* TransferTableSpecialTrack::first_state_label() const {
    return transfer_mode == SpecialTrackType::tilt_track ? "READY POS" : "LEFT";
}

char const* TransferTableSpecialTrack::second_state_label() const {
    return transfer_mode == SpecialTrackType::tilt_track ? "DROP POS" : "RIGHT";
}

void TransferTableSpecialTrack::release_hosted_objects() {
    NLSpecialTrack::release_hosted_objects();
    tilt_table_object.reset();
}

TransferTableSpecialTrack::~TransferTableSpecialTrack() {
    remove_branch_trigger_listener(this);
    tilt_table_object.reset();
    sound_slots[0].sounds.reset();
    sound_slots[1].sounds.reset();
    sound_slots[1].trigger.reset();
    sound_slots[0].trigger.reset();
}

void TransferTableSpecialTrack::bogie_passed(NLTrackTrigger const* trigger, NLTrain*, std::int32_t, std::int32_t, std::int32_t bogie_index,
                                               std::int32_t) {
    SwitchSoundSlot* slot;
    if (sound_slots[0].trigger.get() == trigger) {
        slot = &sound_slots[0];
    } else if (sound_slots[1].trigger.get() == trigger) {
        slot = &sound_slots[1];
    } else {
        return;
    }
    slot->play_passing_sound(bogie_index);
}

void TransferTableSpecialTrack::release_sounds() {
    release_device_sounds_and_unlock();
    for (auto& slot : sound_slots) {
        slot.sounds.reset();
    }
}

void TransferTableSpecialTrack::initialize_state(engine::JobState* job) {
    for (auto& slot : sound_slots) {
        slot.sounds.reset();
    }
    for (auto& slot : sound_slots) {
        slot.sounds = std::make_unique<SwitchSounds>(job);
    }
    update_sound_positions(true);
    NLSpecialTrack::initialize_state(job);
}

std::unique_ptr<BlockNode> TransferTableSpecialTrack::block_node(bool scripted) {
    auto const index = static_cast<std::int64_t>(table_branch);
    if (table_branch == -1) {
        return nullptr;
    }
    auto const& branches = branch_tracks;
    if (branches.empty()) {
        return nullptr;
    }
    auto* const branch = branches[index].get();
    auto& section = branch->segment_section_part().section;
    auto const placed = section.settings.brake_mode == BrakeMode::block;
    auto* const entry_section = placed ? &section : nullptr;
    if (!scripted) {
        return std::make_unique<TransferBlockNode>(entry_section, this, owner_coaster);
    }
    if (placed) {
        return std::make_unique<ScriptedTransferBlockNode>(&section, this, owner_coaster);
    }
    return nullptr;
}

namespace {
constexpr auto free_node_flags = static_cast<SupportFlag>(0x44000000);

constexpr auto beam_flags_default = free_node_flags | SupportFlag::open_caps_for_lods;

constexpr auto beam_flags_unidentified = beam_flags_default | static_cast<SupportFlag>(0x10000000);

constexpr auto BACK_DEPTH = -0.05f;

constexpr auto FRONT_DEPTH = 0.05f;

constexpr auto CROSS_BEAM_SIZE = 0.3f;
}

void TransferTableSpecialTrack::build_branch_objects(engine::JobState* job_state, PathTable* table, CoasterIntern* intern) {
    auto* const coaster = owner_coaster;
    if (coaster != nullptr && transfer_mode == SpecialTrackType::tilt_track && display_structure != 1 && table_branch != -1) {
        engine::IntrusivePointer<engine::Entity> entity;
        CoasterStyleSettings settings(coaster->style_settings);
        auto* const branch = branch_tracks[static_cast<std::int64_t>(table_branch)].get();
        branch->segment_section_part().segment.settings.apply_overrides(&settings);
        engine::FilePath path = parameters().tilter_object;
        auto resolved = true;
        if (path.text.empty()) {
            resolved = false;
        } else if (path.text[0] != '/' && path.protocol_separator() == -1) {
            engine::FilePath base = coaster->style->track_style->core.data_folder;
            base.append_path(path);
            path.assign(base);
        }
        auto frame = engine::Matrix4x3rm<float>::identity();
        if (resolved) {
            std::vector<engine::IntrusivePointer<engine::GameObject>> extra_objects;
            auto* const park = coaster->park;
            if (park != nullptr) {
                ModuleEntry options;
                options.new_specular = true;
                entity = intern->build_device_part_entity(job_state, table, park, &path, &frame, &settings, 0, 1.0f, 0, &options, &extra_objects);
            }
            if (entity.get() != nullptr) {
                auto* const object = static_cast<engine::GameObject*>(entity.get());
                engine::convert(NLSpecialTrack::frame, frame);
                place_hosted_object(object, frame);
                for (auto const& extra : extra_objects) {
                    if (extra != nullptr) {
                        place_hosted_object(extra.get(), frame);
                    }
                }
            }
            if (entity.get() != static_cast<engine::Entity*>(tilt_table_object.get())) {
                tilt_table_object = engine::IntrusivePointer<engine::GameObject>::retained(static_cast<engine::GameObject*>(entity.get()));
            }
        }
        auto const cache_index = coaster->index_of_base_track(branch);
        auto* const supports = coaster->supports.get();
        auto const flagged = branch->movable_branch;
        SupportCacheIndexScope const cache_scope{.supports = supports, .previous = supports->current_cache_index};
        supports->current_cache_index = flagged ? cache_index : -1;
        auto const level_flags = support_level_flags(0);
        auto const flags = level_flags | (flagged ? beam_flags_unidentified : beam_flags_default);
        auto const table_width = static_cast<float>(parameters().tilter_width);
        auto const tilter_y = parameters().tilter_y;
        auto const tilter_x = parameters().tilter_x;
        auto const half_width = table_width * 0.5f;
        auto const half_width_double = static_cast<double>(half_width);
        auto const side_shift = tilter_x > 0.0 ? -half_width_double : half_width_double;
        (*branch).load_branch_frame(StepCoord{}, frame);
        auto const first_coordinate = static_cast<float>(tilter_y);
        auto const second_coordinate = static_cast<float>(tilter_x + side_shift);
        auto* const lower_first = supports->add_free_node_at(
            transformed_point(frame, {.x = first_coordinate, .y = second_coordinate, .z = BACK_DEPTH}), free_node_flags);
        auto const mirrored_coordinate = -first_coordinate;
        auto* const lower_second = supports->add_free_node_at(
            transformed_point(frame, {.x = mirrored_coordinate, .y = second_coordinate, .z = BACK_DEPTH}), free_node_flags);
        (*branch).load_branch_frame(branch->upper_step_coord(), frame);
        auto* const upper_first = supports->add_free_node_at(
            transformed_point(frame, {.x = first_coordinate, .y = second_coordinate, .z = FRONT_DEPTH}), free_node_flags);
        auto* const upper_second = supports->add_free_node_at(
            transformed_point(frame, {.x = mirrored_coordinate, .y = second_coordinate, .z = FRONT_DEPTH}), free_node_flags);
        auto const color = settings.main_color;
        if (lower_first != nullptr && upper_first != nullptr) {
            supports->add_table_beam(lower_first, upper_first, flags, CROSS_BEAM_SIZE, table_width, frame, color);
        }
        if (lower_second != nullptr && upper_second != nullptr) {
            supports->add_table_beam(lower_second, upper_second, flags, CROSS_BEAM_SIZE, table_width, frame, color);
        }
        auto const& trace = branch->trace(TrackTrace::center);
        auto const rung_count = static_cast<std::int32_t>(std::ceil(trace.total_length * 0.5));
        if (rung_count >= 1) {
            auto const step = trace.total_length / static_cast<double>(rung_count);
            for (std::int32_t index = 0; index != rung_count; ++index) {
                auto const distance = step * 0.5 + step * static_cast<double>(index);
                auto const coord = trace.step_coord_from_distance(distance, nullptr, nullptr);
                (*branch).load_branch_frame(coord, frame);
                auto* const first = supports->add_free_node_at(transformed_point(frame, {.x = first_coordinate, .y = second_coordinate, .z = 0.0f}),
                                                               free_node_flags);
                auto* const second = supports->add_free_node_at(
                    transformed_point(frame, {.x = mirrored_coordinate, .y = second_coordinate, .z = 0.0f}), free_node_flags);
                if (first == nullptr || second == nullptr) {
                    continue;
                }
                supports->add_table_beam(first, second, flags, 0.15f, half_width, frame, color);
            }
        }
    }
    update_branch_hosted_objects();
}
}
