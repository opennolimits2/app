#include "nolimits/commands/section_settings_command.hpp"

#include "engine/allege.hpp"
#include "engine/job_state.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/brake_settings_dialog.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_commands.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/commands/fix_trains_start_block_name_command.hpp"
#include "nolimits/lift_settings_dialog.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/station_settings_dialog.hpp"
#include "nolimits/storage_settings_dialog.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track_segmentation.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/transport_settings_dialog.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace nolimits {
namespace {
constexpr std::uint32_t SECTION_CHANGES = 0x200;
}

void SectionSettingsCommand::undo(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto const& sections = coaster->track_at(track_index).segmentation()->sections;
    sections[static_cast<std::size_t>(static_cast<std::int64_t>(section_index))]->apply_settings(previous_settings);
    coaster->add_changes(SECTION_CHANGES);
}

bool SectionSettingsCommand::edit_station_settings(NLCoaster& coaster, NLSection& section) {
    auto* const track_style = coaster.style->track_style.get();
    auto const& previous = previous_settings;
    auto* const created = new StationSettingsDialog(park);
    engine::IntrusivePointer<StationSettingsDialog> const dialog{created};
    track_style->transport_names(&section, &created->friction_tire_text, &created->linear_motor_text);
    track_style->brake_names(&section, &created->friction_brake_text, &created->magnetic_brake_text);
    created->maintenance_mode = coaster.operating_mode == OperatingMode::maintenance_guarded;
    created->shuttle_backwards_start = previous.shuttle_backwards_start;
    created->dispatch_time_mean = previous.dispatch_time_mean;
    created->minimum_dispatch_time = previous.minimum_dispatch_time;
    created->maximum_dispatch_time = previous.maximum_dispatch_time;
    created->dispatch_time_deviation = previous.dispatch_time_deviation;
    created->station_display = previous.station_display;
    created->control_panel = previous.control_panel;
    created->control_panel_object_name.assign(previous.control_panel_object_name());
    created->entrance_stairs = previous.entrance_stairs;
    created->exit_stairs = previous.exit_stairs;
    created->station_colors = {previous.station_colors[0].channels, previous.station_colors[1].channels};
    created->third_station_color = previous.station_colors[2].channels;
    created->brake_type = static_cast<std::uint32_t>(previous.brake_type);
    created->transport_enabled = previous.transport_enabled;
    created->transport_type = static_cast<std::uint32_t>(previous.transport_type);
    created->transport_speed = previous.transport_speed;
    created->transport_acceleration = previous.transport_acceleration;
    created->transport_deceleration = previous.transport_deceleration;
    created->brake_deceleration = previous.brake_deceleration;
    created->extra_block_length = previous.extra_block_length;
    created->launch_enabled = previous.brake_opened_by_transport;
    created->launch_acceleration = previous.launch_acceleration;
    created->launch_speed = previous.launch_speed;
    created->right_entrance = previous.right_entrance;
    created->gates_disabled = previous.gates_disabled;
    created->pass_through_count = previous.pass_through_count;
    created->station_index = section.station_id.value;
    created->synchronized_stations.assign(previous.synchronized_stations.begin(), previous.synchronized_stations.end());
    coaster.collect_other_section_names(&section, &created->other_section_names);
    created->name.assign(previous.name());
    if (created->run_modal() != engine::gui::DialogResult::accepted) {
        return false;
    }
    auto& settings = this->settings;
    settings.name().assign(created->name);
    settings.shuttle_backwards_start = created->shuttle_backwards_start;
    settings.dispatch_time_mean = created->dispatch_time_mean;
    settings.minimum_dispatch_time = created->minimum_dispatch_time;
    settings.maximum_dispatch_time = created->maximum_dispatch_time;
    settings.dispatch_time_deviation = created->dispatch_time_deviation;
    settings.station_display = created->station_display;
    settings.control_panel = created->control_panel;
    settings.control_panel_object_name().assign(created->control_panel_object_name);
    settings.entrance_stairs = created->entrance_stairs;
    settings.exit_stairs = created->exit_stairs;
    settings.station_colors[0].channels = created->station_colors[0];
    settings.station_colors[1].channels = created->station_colors[1];
    settings.station_colors[2].channels = created->third_station_color;
    settings.brake_type = static_cast<BrakeType>(created->brake_type);
    settings.transport_enabled = created->transport_enabled;
    settings.transport_type = static_cast<TransportType>(created->transport_type);
    settings.transport_speed = created->transport_speed;
    settings.transport_acceleration = created->transport_acceleration;
    settings.transport_deceleration = created->transport_deceleration;
    settings.brake_deceleration = created->brake_deceleration;
    settings.brake_opened_by_transport = created->launch_enabled;
    settings.launch_speed = created->launch_speed;
    settings.launch_acceleration = created->launch_acceleration;
    settings.extra_block_length = created->extra_block_length;
    settings.gates_disabled = created->gates_disabled;
    settings.pass_through_count = created->pass_through_count;
    settings.right_entrance = created->right_entrance;
    settings.synchronized_stations.assign(created->synchronized_stations.data(),
                                          created->synchronized_stations.data() + created->synchronized_stations.size());
    return true;
}

bool SectionSettingsCommand::edit_lift_settings(NLCoaster& coaster, NLSection& section) {
    auto* const track_style = coaster.style->track_style.get();
    auto const& previous = previous_settings;
    auto* const created = new LiftSettingsDialog();
    engine::IntrusivePointer<LiftSettingsDialog> const dialog{created};
    std::string unused_second_text;
    track_style->transport_names(&section, &created->tire_drive_text, &unused_second_text);
    auto const not_maintenance = coaster.operating_mode != OperatingMode::maintenance_guarded;
    created->shuttle_mode = coaster.operating_mode == OperatingMode::maintenance_guarded;
    created->anti_rollback = previous.anti_rollback;
    created->dive_coaster_mode = (previous.lift_stop_and_go != 0) & not_maintenance;
    created->silent_lift = previous.silent_lift;
    created->shuttle_gentle_second_pass = previous.shuttle_gentle_second_pass;
    created->lift_type = static_cast<std::int32_t>(previous.lift_type);
    created->motor_type = static_cast<std::int32_t>(previous.lift_motor_type);
    created->speed = previous.lift_speed;
    created->acceleration = previous.lift_acceleration;
    created->deceleration = previous.lift_deceleration;
    created->extra_block_length = previous.extra_block_length;
    created->no_block = previous.lift_runs_with_train;
    coaster.collect_other_section_names(&section, &created->other_section_names);
    created->name.assign(previous.name());
    if (created->run_modal() != engine::gui::DialogResult::accepted) {
        return false;
    }
    auto& settings = this->settings;
    settings.anti_rollback = created->anti_rollback;
    settings.lift_stop_and_go = created->dive_coaster_mode;
    settings.silent_lift = created->silent_lift;
    settings.shuttle_gentle_second_pass = created->shuttle_gentle_second_pass;
    settings.lift_type = static_cast<LiftType>(created->lift_type);
    settings.lift_motor_type = static_cast<LiftMotorType>(created->motor_type);
    settings.lift_speed = created->speed;
    settings.lift_acceleration = created->acceleration;
    settings.lift_deceleration = created->deceleration;
    settings.extra_block_length = created->extra_block_length;
    settings.name().assign(created->name);
    settings.lift_runs_with_train = created->no_block;
    return true;
}

bool SectionSettingsCommand::edit_transport_settings(NLCoaster& coaster, NLSection& section) {
    auto* const track_style = coaster.style->track_style.get();
    auto const& previous = previous_settings;
    auto* const created = new TransportSettingsDialog();
    engine::IntrusivePointer<TransportSettingsDialog> const dialog{created};
    track_style->transport_names(&section, &created->friction_tire_text, &created->linear_motor_text);
    coaster.collect_other_section_names(&section, &created->other_section_names);
    created->name.assign(previous.name());
    created->transport_type = previous.transport_type;
    created->speed = previous.transport_speed;
    created->acceleration = previous.transport_acceleration;
    created->deceleration = previous.transport_deceleration;
    created->shuttle_speeding_up_passes = static_cast<std::int32_t>(previous.shuttle_speeding_up_passes);
    created->shuttle_mode = coaster.operating_mode == OperatingMode::maintenance_guarded;
    created->shuttle_speeding_down = previous.shuttle_speeding_down;
    created->shuttle_speeding_down_minimum_speed = previous.shuttle_speeding_down_minimum_speed;
    if (created->run_modal() != engine::gui::DialogResult::accepted) {
        return false;
    }
    auto& settings = this->settings;
    settings.transport_type = static_cast<TransportType>(created->transport_type);
    settings.transport_speed = created->speed;
    settings.transport_acceleration = created->acceleration;
    settings.transport_deceleration = created->deceleration;
    settings.shuttle_speeding_up_passes = static_cast<std::uint32_t>(created->shuttle_speeding_up_passes);
    settings.name().assign(created->name);
    settings.shuttle_speeding_down = created->shuttle_speeding_down != 0;
    settings.shuttle_speeding_down_minimum_speed = created->shuttle_speeding_down_minimum_speed;
    return true;
}

bool SectionSettingsCommand::edit_brake_settings(NLCoaster& coaster, NLSection& section, Track const& track) {
    auto* const track_style = coaster.style->track_style.get();
    auto& previous = previous_settings;
    auto* const created = new BrakeSettingsDialog();
    engine::IntrusivePointer<BrakeSettingsDialog> const dialog{created};
    TransferTableSpecialTrack const* transfer_table = nullptr;
    if (track.special_track() != nullptr) {
        transfer_table = track.special_track()->as_transfer_table_special_track();
    }
    track_style->transport_names(&section, &created->friction_tire_text, &created->linear_motor_text);
    track_style->brake_names(&section, &created->friction_brake_text, &created->magnetic_brake_text);
    created->has_transfer_table = transfer_table != nullptr;
    created->transfer_table_mode_is_four = false;
    if (transfer_table != nullptr) {
        transfer_table->force_brake_section_settings(&previous);
        created->transfer_table_mode_is_four = transfer_table->transfer_mode == SpecialTrackType::tilt_track;
    }
    created->transport_speed = previous.transport_speed;
    created->transport_acceleration = previous.transport_acceleration;
    created->transport_deceleration = previous.transport_deceleration;
    created->trim_speed = previous.trim_speed;
    created->trim_speed_tolerance = previous.trim_speed_tolerance;
    created->brake_deceleration = previous.brake_deceleration;
    created->trigger_section_position = previous.trigger_section_position;
    created->wait_time = previous.wait_time;
    created->maintenance_mode = coaster.operating_mode == OperatingMode::maintenance_guarded;
    created->brake_mode = static_cast<std::uint32_t>(previous.brake_mode);
    created->brake_type = static_cast<std::uint32_t>(previous.brake_type);
    created->transport_enabled = previous.transport_enabled;
    created->transport_type = static_cast<std::uint8_t>(previous.transport_type);
    created->trigger_train_position = previous.trigger_train_position;
    created->complete_stop = previous.complete_stop;
    created->launch_enabled = previous.brake_opened_by_transport;
    created->launch_acceleration = previous.launch_acceleration;
    created->launch_speed = previous.launch_speed;
    created->extra_block_length = previous.extra_block_length;
    coaster.collect_other_section_names(&section, &created->other_section_names);
    created->name.assign(previous.name());
    if (created->run_modal() != engine::gui::DialogResult::accepted) {
        return false;
    }
    auto& settings = this->settings;
    settings.brake_mode = static_cast<BrakeMode>(created->brake_mode);
    settings.name().assign(created->name);
    settings.brake_type = static_cast<BrakeType>(created->brake_type);
    settings.transport_enabled = created->transport_enabled;
    settings.transport_type = static_cast<TransportType>(created->transport_type);
    settings.transport_speed = created->transport_speed;
    settings.transport_acceleration = created->transport_acceleration;
    settings.transport_deceleration = created->transport_deceleration;
    settings.brake_deceleration = created->brake_deceleration;
    settings.trigger_train_position = created->trigger_train_position;
    settings.trim_speed = created->trim_speed;
    settings.trim_speed_tolerance = created->trim_speed_tolerance;
    settings.trigger_section_position = created->trigger_section_position;
    settings.wait_time = created->wait_time;
    settings.complete_stop = created->complete_stop;
    settings.brake_opened_by_transport = created->launch_enabled;
    settings.launch_speed = created->launch_speed;
    settings.launch_acceleration = created->launch_acceleration;
    settings.extra_block_length = created->extra_block_length;
    if (transfer_table != nullptr) {
        transfer_table->force_brake_section_settings(&settings);
    }
    return true;
}

bool SectionSettingsCommand::edit_storage_settings(NLCoaster& coaster, NLSection& section) {
    auto* const track_style = coaster.style->track_style.get();
    auto const& previous = previous_settings;
    auto* const created = new StorageSettingsDialog();
    engine::IntrusivePointer<StorageSettingsDialog> const dialog{created};
    track_style->transport_names(&section, &created->first_transport_text, &created->second_transport_text);
    coaster.collect_other_section_names(&section, &created->other_section_names);
    created->name.assign(previous.name());
    created->transport_enabled = previous.transport_enabled;
    created->transport_type = previous.transport_type;
    created->building = previous.storage_building;
    created->roof_color = previous.storage_colors[0].channels;
    created->frame_color = previous.storage_colors[1].channels;
    created->side_color = previous.storage_colors[2].channels;
    if (created->run_modal() != engine::gui::DialogResult::accepted) {
        return false;
    }
    auto& settings = this->settings;
    settings.name().assign(created->name);
    settings.transport_enabled = created->transport_enabled;
    settings.transport_type = static_cast<TransportType>(created->transport_type);
    settings.storage_building = created->building;
    settings.storage_colors[0].channels = created->roof_color;
    settings.storage_colors[1].channels = created->frame_color;
    settings.storage_colors[2].channels = created->side_color;
    return true;
}

SectionSettingsCommand::SectionSettingsCommand(Park* owner, std::int32_t new_coaster_index, std::int32_t new_track_index,
                                                   std::int32_t new_section_index)
    : ParkCommand(owner), coaster_index(new_coaster_index), track_index(new_track_index), section_index(new_section_index) {
    set_name("Section Settings");
}

bool SectionSettingsCommand::execute(engine::JobState* job_state) {
    auto coaster_reference = park->retain_coaster(coaster_index);
    auto* const coaster = coaster_reference.get();
    auto const& track = coaster->checked_track(static_cast<std::uint64_t>(static_cast<std::int64_t>(track_index)));
    auto* const section = track.segmentation()->sections[static_cast<std::size_t>(static_cast<std::int64_t>(section_index))];
    if (first_execution) {
        first_execution = false;
        previous_settings = section->settings;
        settings = previous_settings;
        bool accepted = false;
        switch (section->settings.type) {
        case SectionType::station:
            accepted = edit_station_settings(*coaster, *section);
            break;
        case SectionType::lift:
            accepted = edit_lift_settings(*coaster, *section);
            break;
        case SectionType::transport:
            accepted = edit_transport_settings(*coaster, *section);
            break;
        case SectionType::brake:
            accepted = edit_brake_settings(*coaster, *section, track);
            break;
        case SectionType::storage:
            accepted = edit_storage_settings(*coaster, *section);
            break;
        default:
            break;
        }
        if (!accepted) {
            return false;
        }
    }
    section->apply_settings(settings);
    std::uint32_t const changes = 0x200;
    coaster->add_changes(changes);
    auto const& previous_name = previous_settings.name();
    auto const& name = settings.name();
    if (name.size() != previous_name.size() || std::memcmp(name.data(), previous_name.data(), name.size()) != 0) {
        auto rename = engine::IntrusivePointer<NLCommand>{new FixTrainsStartBlockNameCommand(park, coaster_index, previous_name.c_str(), name.c_str())};
        add_following(job_state, rename.get());
    }
    return true;
}
}
