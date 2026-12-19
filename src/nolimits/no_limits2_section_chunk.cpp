#include "nolimits/no_limits2_section_chunk.hpp"

#include "engine/log_function.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/park_file.hpp"
#include "nolimits/park_write_chunks.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/train_setup.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
using engine::ChunkedFile;

using engine::File;

constexpr std::uint32_t SECTION_TYPE_COUNT = 6;

constexpr std::uint8_t LARGEST_SECTION_CHOICE = 2;

constexpr std::uint8_t largest_brake_option = 1;

constexpr std::uint8_t largest_station_option = 4;

constexpr std::uint32_t LARGEST_LIFT_CHOICE = 2;

char const newer_version_message[] = "This coaster might require a newer application version to work correctly!\n";
}

std::uint32_t NoLimits2SectionChunk::identifier() const {
    return chunk_identifier("SECT");
}

void NoLimits2SectionChunk::write(File* file) const {
    ChunkedFile::write_uint32(file, static_cast<std::uint8_t>(settings.type));
    ChunkedFile::write_unicode_string(file, settings.name());
    ChunkedFile::write_padding(file, 0x1a);
}

void NoLimits2SectionChunk::read(File* file) {
    auto type = ChunkedFile::read_uint32(file);
    if (type >= SECTION_TYPE_COUNT) {
        engine::log_warning("Track contains unknown section with id=%d.\n", type);
        engine::log_warning(newer_version_message);
        type = 0;
    }
    settings.type = static_cast<SectionType>(type);
    ChunkedFile::read_unicode_string(file, settings.name());
    ChunkedFile::skip(file, 0x1a);
}

std::uint32_t NoLimits2SectionChunk::BrakeChunk::identifier() const {
    return chunk_identifier("BRKE");
}

void NoLimits2SectionChunk::BrakeChunk::write(File* file) const {
    ChunkedFile::write_bool(file, settings->brake_mode == BrakeMode::block);
    ChunkedFile::write_uint8(file, static_cast<std::uint8_t>(settings->brake_type));
    ChunkedFile::write_double(file, settings->brake_deceleration);
    ChunkedFile::write_double(file, settings->trim_speed);
    ChunkedFile::write_double(file, settings->trim_speed_tolerance);
    ChunkedFile::write_uint8(file, settings->trigger_train_position);
    ChunkedFile::write_double(file, settings->trigger_section_position);
    ChunkedFile::write_bool(file, settings->complete_stop);
    ChunkedFile::write_double(file, settings->wait_time);
    ChunkedFile::write_padding(file, 0x17);
    ChunkedFile::write_bool(file, settings->transport_enabled);
    ChunkedFile::write_uint8(file, static_cast<std::uint8_t>(settings->transport_type));
    ChunkedFile::write_double(file, settings->transport_speed);
    ChunkedFile::write_double(file, settings->transport_acceleration);
    ChunkedFile::write_double(file, settings->transport_deceleration);
    ChunkedFile::write_bool(file, settings->brake_opened_by_transport);
    ChunkedFile::write_double(file, settings->launch_acceleration);
    ChunkedFile::write_double(file, settings->launch_speed);
    ChunkedFile::write_double(file, settings->extra_block_length);
    ChunkedFile::write_padding(file, 0x4b);
}

void NoLimits2SectionChunk::BrakeChunk::read(File* file) {
    settings->brake_mode = static_cast<BrakeMode>(ChunkedFile::read_bool(file) ^ 1);
    settings->brake_type = static_cast<BrakeType>(clamped_choice(ChunkedFile::read_uint8(file), LARGEST_SECTION_CHOICE));
    settings->brake_deceleration = ChunkedFile::read_double(file);
    settings->trim_speed = ChunkedFile::read_double(file);
    settings->trim_speed_tolerance = ChunkedFile::read_double(file);
    settings->trigger_train_position = clamped_choice(ChunkedFile::read_uint8(file), largest_brake_option);
    auto const fraction = ChunkedFile::read_double(file);
    settings->trigger_section_position = fraction > 0.0 ? std::fmin(fraction, 1.0) : 0.0;
    settings->complete_stop = ChunkedFile::read_bool(file);
    settings->wait_time = ChunkedFile::read_double(file);
    ChunkedFile::skip(file, 0x17);
    settings->transport_enabled = ChunkedFile::read_bool(file);
    settings->transport_type = static_cast<TransportType>(clamped_choice(ChunkedFile::read_uint8(file), LARGEST_SECTION_CHOICE));
    settings->transport_speed = ChunkedFile::read_double(file);
    settings->transport_acceleration = ChunkedFile::read_double(file);
    settings->transport_deceleration = ChunkedFile::read_double(file);
    settings->brake_opened_by_transport = ChunkedFile::read_bool(file);
    settings->launch_acceleration = ChunkedFile::read_double(file);
    settings->launch_speed = ChunkedFile::read_double(file);
    settings->extra_block_length = ChunkedFile::read_double(file);
    ChunkedFile::skip(file, 0x4b);
}

std::uint32_t NoLimits2SectionChunk::TransportChunk::identifier() const {
    return chunk_identifier("TRNS");
}

void NoLimits2SectionChunk::TransportChunk::write(File* file) const {
    ChunkedFile::write_uint8(file, static_cast<std::uint8_t>(settings->transport_type));
    ChunkedFile::write_double(file, settings->transport_speed);
    ChunkedFile::write_double(file, settings->transport_acceleration);
    ChunkedFile::write_double(file, settings->transport_deceleration);
    ChunkedFile::write_uint32(file, settings->shuttle_speeding_up_passes);
    ChunkedFile::write_bool(file, settings->shuttle_speeding_down);
    ChunkedFile::write_double(file, settings->shuttle_speeding_down_minimum_speed);
    ChunkedFile::write_padding(file, 0x1a);
}

void NoLimits2SectionChunk::TransportChunk::read(File* file) {
    settings->transport_type = static_cast<TransportType>(clamped_choice(ChunkedFile::read_uint8(file), LARGEST_SECTION_CHOICE));
    settings->transport_speed = ChunkedFile::read_double(file);
    settings->transport_acceleration = ChunkedFile::read_double(file);
    settings->transport_deceleration = ChunkedFile::read_double(file);
    settings->shuttle_speeding_up_passes = ChunkedFile::read_uint32(file);
    settings->shuttle_speeding_down = ChunkedFile::read_bool(file);
    settings->shuttle_speeding_down_minimum_speed = ChunkedFile::read_double(file);
    ChunkedFile::skip(file, 0x1a);
}

std::uint32_t NoLimits2SectionChunk::StationChunk::identifier() const {
    return chunk_identifier("STTN");
}

void NoLimits2SectionChunk::StationChunk::read(File* file) {
    settings->transport_enabled = ChunkedFile::read_bool(file);
    settings->transport_type = static_cast<TransportType>(clamped_choice(ChunkedFile::read_uint8(file), LARGEST_SECTION_CHOICE));
    settings->transport_speed = ChunkedFile::read_double(file);
    settings->transport_acceleration = ChunkedFile::read_double(file);
    settings->transport_deceleration = ChunkedFile::read_double(file);
    settings->brake_deceleration = ChunkedFile::read_double(file);
    settings->dispatch_time_mean = ChunkedFile::read_double(file);
    settings->minimum_dispatch_time = ChunkedFile::read_double(file);
    settings->maximum_dispatch_time = ChunkedFile::read_double(file);
    settings->dispatch_time_deviation = ChunkedFile::read_double(file);
    settings->brake_opened_by_transport = ChunkedFile::read_bool(file);
    settings->launch_acceleration = ChunkedFile::read_double(file);
    settings->launch_speed = ChunkedFile::read_double(file);
    settings->gates_disabled = ChunkedFile::read_bool(file);
    settings->pass_through_count = static_cast<std::int32_t>(ChunkedFile::read_uint32(file));
    settings->shuttle_backwards_start = ChunkedFile::read_bool(file);
    settings->station_id = ChunkedFile::read_uint32(file);
    auto const count = ChunkedFile::read_uint32(file);
    for (std::uint32_t index = 0; index != count; ++index) {
        auto const station = ChunkedFile::read_uint32(file);
        settings->synchronized_stations.push_back(station);
    }
    settings->extra_block_length = ChunkedFile::read_double(file);
    settings->brake_type = static_cast<BrakeType>(clamped_choice(ChunkedFile::read_uint8(file), LARGEST_SECTION_CHOICE));
    settings->right_entrance = ChunkedFile::read_bool(file);
    settings->station_display = static_cast<StationBuildingOption>(clamped_choice(ChunkedFile::read_uint8(file), largest_station_option));
    settings->entrance_stairs = static_cast<StationStairs>(clamped_choice(ChunkedFile::read_uint8(file), largest_station_option));
    settings->exit_stairs = static_cast<StationStairs>(clamped_choice(ChunkedFile::read_uint8(file), largest_station_option));
    auto const custom_colors = ChunkedFile::read_bool(file);
    auto const first_color = ChunkedFile::read_color(file);
    auto const second_color = ChunkedFile::read_color(file);
    auto const third_color = ChunkedFile::read_color(file);
    if (custom_colors) {
        settings->station_colors[1] = second_color;
        settings->station_colors[2] = first_color;
        settings->station_colors[0] = third_color;
    }
    settings->control_panel = static_cast<StationControlPanelOption>(clamped_choice(ChunkedFile::read_uint8(file), LARGEST_SECTION_CHOICE));
    ChunkedFile::skip(file, 0x8d);
}

std::uint32_t NoLimits2SectionChunk::StationChunk::ControlPanelObjectNameChunk::identifier() const {
    return chunk_identifier("STA0");
}

void NoLimits2SectionChunk::StationChunk::ControlPanelObjectNameChunk::write(File* file) const {
    ChunkedFile::write_string(file, settings->control_panel_object_name());
    ChunkedFile::write_padding(file, 0x10);
}

void NoLimits2SectionChunk::StationChunk::ControlPanelObjectNameChunk::read(File* file) {
    ChunkedFile::read_string(file, &settings->control_panel_object_name());
    ChunkedFile::skip(file, 0x10);
}

std::uint32_t NoLimits2SectionChunk::LiftChunk::identifier() const {
    return chunk_identifier("LIFT");
}

void NoLimits2SectionChunk::LiftChunk::write(File* file) const {
    ChunkedFile::write_uint32(file, static_cast<std::uint8_t>(settings->lift_type));
    ChunkedFile::write_uint32(file, static_cast<std::uint8_t>(settings->lift_motor_type));
    ChunkedFile::write_double(file, settings->lift_speed);
    ChunkedFile::write_double(file, settings->lift_acceleration);
    ChunkedFile::write_double(file, settings->lift_deceleration);
    ChunkedFile::write_bool(file, !settings->anti_rollback);
    ChunkedFile::write_bool(file, settings->shuttle_gentle_second_pass);
    ChunkedFile::write_double(file, settings->extra_block_length);
    ChunkedFile::write_bool(file, settings->lift_stop_and_go);
    ChunkedFile::write_bool(file, settings->silent_lift);
    ChunkedFile::write_bool(file, settings->lift_runs_with_train);
    ChunkedFile::write_padding(file, 0x1b);
}

void NoLimits2SectionChunk::LiftChunk::read(File* file) {
    settings->lift_type = static_cast<LiftType>(clamped_choice(ChunkedFile::read_uint32(file), LARGEST_LIFT_CHOICE));
    settings->lift_motor_type = static_cast<LiftMotorType>(clamped_choice(ChunkedFile::read_uint32(file), LARGEST_LIFT_CHOICE));
    settings->lift_speed = ChunkedFile::read_double(file);
    settings->lift_acceleration = ChunkedFile::read_double(file);
    settings->lift_deceleration = ChunkedFile::read_double(file);
    settings->anti_rollback = !ChunkedFile::read_bool(file);
    settings->shuttle_gentle_second_pass = ChunkedFile::read_bool(file);
    settings->extra_block_length = ChunkedFile::read_double(file);
    settings->lift_stop_and_go = ChunkedFile::read_bool(file);
    settings->silent_lift = ChunkedFile::read_bool(file);
    settings->lift_runs_with_train = ChunkedFile::read_bool(file);
    ChunkedFile::skip(file, 0x1b);
}

std::uint32_t NoLimits2SectionChunk::StorageChunk::identifier() const {
    return chunk_identifier("STOR");
}

void NoLimits2SectionChunk::StorageChunk::write(File* file) const {
    ChunkedFile::write_bool(file, settings->transport_enabled);
    ChunkedFile::write_uint8(file, static_cast<std::uint8_t>(settings->transport_type));
    ChunkedFile::write_uint8(file, settings->storage_building);
    ChunkedFile::write_color(file, settings->storage_colors[0]);
    ChunkedFile::write_color(file, settings->storage_colors[2]);
    ChunkedFile::write_color(file, settings->storage_colors[1]);
    ChunkedFile::write_padding(file, 0x14);
}

void NoLimits2SectionChunk::StorageChunk::read(File* file) {
    settings->transport_enabled = ChunkedFile::read_bool(file);
    settings->transport_type = static_cast<TransportType>(clamped_choice(ChunkedFile::read_uint8(file), LARGEST_SECTION_CHOICE));
    settings->storage_building = clamped_choice<std::uint8_t>(ChunkedFile::read_uint8(file), 1);
    settings->storage_colors[0] = ChunkedFile::read_color(file);
    settings->storage_colors[2] = ChunkedFile::read_color(file);
    settings->storage_colors[1] = ChunkedFile::read_color(file);
    ChunkedFile::skip(file, 0x14);
}

ChunkedFileChunk* NoLimits2SectionChunk::StationChunk::create_sub_chunk(File*, std::uint32_t sub_identifier, std::uint32_t,
                                                                          ChunkedFileChunkOwner* owner) {
    if (sub_identifier == chunk_identifier("STA0")) {
        auto created = std::make_unique<ControlPanelObjectNameChunk>();
        created->settings = settings;
        *owner = std::move(created);
    }
    return owner->get();
}

ChunkedFileChunk* NoLimits2SectionChunk::StationChunk::sub_chunk(File*, std::uint32_t index, ChunkedFileChunkOwner* owner) const {
    if (index != 0 || settings->control_panel_object_name().empty()) {
        return owner->get();
    }
    auto created = std::make_unique<ControlPanelObjectNameChunk>();
    created->settings = settings;
    *owner = std::move(created);
    return owner->get();
}

void NoLimits2SectionChunk::assign_section(NLSection const& section) {
    settings = section.settings;
    settings.station_id = static_cast<std::uint32_t>(section.station_id.value);
}
}
