#include "nolimits/commands/special_track_properties_command.hpp"

#include "engine/gui/gui_message_dialog.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_commands.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/editor_command_actions.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_parameters.hpp"
#include "nolimits/special_track_properties.hpp"
#include "nolimits/special_track_properties_dialog.hpp"
#include "nolimits/switch_track_dialog.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/tilt_element_properties_dialog.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/transfer_table_dialog.hpp"
#include "nolimits/transfer_table_special_track.hpp"
#include "nolimits/unit_system_calls.hpp"
#include "nolimits/version.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace nolimits {
namespace {
constexpr std::uint32_t SPECIAL_TRACK_PROPERTY_CHANGES = 0x2002;
}

void SpecialTrackPropertiesCommand::undo(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto* const special_track = coaster->special_track_at_index(special_track_index);
    if (special_track != nullptr) {
        auto* const transfer_table = const_cast<TransferTableSpecialTrack*>(special_track->as_transfer_table_special_track());
        auto* const switch_track = const_cast<SwitchTrackSpecialTrack*>(special_track->as_switch_track());
        NLSpecialTrack* changed = nullptr;
        if (transfer_table != nullptr) {
            changed = transfer_table;
            changed->set_name(previous_name);
            changed->set_placement(previous_position, previous_rotation);
            transfer_table->set_settings(previous_transfer_table_settings);
            changed->set_state(previous_state, true);
            changed->set_switch_time(previous_switch_time);
        } else if (switch_track != nullptr) {
            changed = switch_track;
            changed->set_name(previous_name);
            changed->set_placement(previous_position, previous_rotation);
            switch_track->set_style(previous_switch_style);
            changed->set_state(previous_state, true);
            changed->set_switch_time(previous_switch_time);
        }
        if (changed != nullptr) {
            changed->locked = previous_locked;
        }
    }
    coaster->add_changes(SPECIAL_TRACK_PROPERTY_CHANGES);
}

namespace {
constexpr std::int32_t TRANSFER_TABLE_MINIMUM_TRACK_COUNT = 2;

constexpr std::int32_t TRANSFER_TABLE_MAXIMUM_TRACK_COUNT = 32;

constexpr auto ZERO = 0.0;

struct PropertiesScope {
    SpecialTrackProperties value;

    PropertiesScope(PropertiesScope const&) = delete;
    PropertiesScope& operator=(PropertiesScope const&) = delete;
    PropertiesScope() = default;
};
}

bool SpecialTrackPropertiesCommand::edit_tilt_element(SpecialTrackProperties const& local) {
    auto const& previous = previous_transfer_table_settings;
    auto* const created = new TiltElementPropertiesDialog();
    engine::IntrusivePointer<TiltElementPropertiesDialog> const dialog{created};
    created->properties.copy_properties(local);
    created->display_structure = static_cast<std::int32_t>(static_cast<std::int8_t>(previous.display_structure));
    created->length = unit_system().get()->length_to_unit(previous.table_length);
    created->pre_delay = previous.wait_before_drop;
    created->post_delay = previous.wait_after_drop;
    created->final_angle = previous.drop_angle;
    if (created->run_modal() != engine::gui::DialogResult::accepted) {
        return false;
    }
    auto const& edited = created->properties;
    name.assign(edited.name);
    position = unit_system()->position_from_unit(edited.position);
    rotation = engine::radians(edited.rotation);
    switch_time = static_cast<float>(engine::propagating_maximum(static_cast<double>(edited.switch_time), static_cast<double>(0.1f)));
    locked = edited.locked;
    state = previous_state;
    transfer_table_settings.wait_before_drop = engine::propagating_maximum(created->pre_delay, ZERO);
    transfer_table_settings.wait_after_drop = engine::propagating_maximum(created->post_delay, ZERO);
    transfer_table_settings.drop_angle = created->final_angle;
    transfer_table_settings.table_length = unit_system().get()->length_from_unit(created->length);
    transfer_table_settings.display_structure = static_cast<std::uint8_t>(created->display_structure);
    return true;
}

bool SpecialTrackPropertiesCommand::edit_transfer_table_dialog(SpecialTrackProperties const& local) {
    auto const& previous = previous_transfer_table_settings;
    auto* const created = new TransferTableDialog();
    engine::IntrusivePointer<TransferTableDialog> const dialog{created};
    created->properties.copy_properties(local);
    created->display_structure = static_cast<std::int32_t>(static_cast<std::int8_t>(previous.display_structure));
    created->minimum_track_count = TRANSFER_TABLE_MINIMUM_TRACK_COUNT;
    created->maximum_track_count = TRANSFER_TABLE_MAXIMUM_TRACK_COUNT;
    created->track_count = static_cast<std::int32_t>(previous.plug_count);
    created->default_track = static_cast<std::int32_t>(previous.transfer_count) + 1;
    created->current_track = previous_state + 1;
    created->length = unit_system().get()->length_to_unit(previous.table_length);
    created->distance = unit_system().get()->length_to_unit(previous.lane_spacing);
    created->drop_angle = previous.drop_angle;
    if (created->run_modal() != engine::gui::DialogResult::accepted) {
        return false;
    }
    auto const& edited = created->properties;
    name.assign(edited.name);
    position = unit_system()->position_from_unit(edited.position);
    rotation = engine::radians(edited.rotation);
    switch_time = edited.switch_time;
    locked = edited.locked;
    state = created->current_track - 1;
    transfer_table_settings.plug_count = static_cast<std::uint32_t>(created->track_count);
    transfer_table_settings.transfer_count = static_cast<std::uint32_t>(created->default_track - 1);
    transfer_table_settings.table_length = unit_system().get()->length_from_unit(created->length);
    transfer_table_settings.lane_spacing = unit_system().get()->length_from_unit(created->distance);
    transfer_table_settings.drop_angle = created->drop_angle;
    transfer_table_settings.display_structure = static_cast<std::uint8_t>(created->display_structure);
    return true;
}

bool SpecialTrackPropertiesCommand::finish_property_change(NLCoaster* coaster) {
    std::uint32_t const changes = 0x2002;
    coaster->add_changes(changes);
    return true;
}

bool SpecialTrackPropertiesCommand::reject_missing_properties() {
    auto const buttons = engine::gui::MessageDialogFlag::ok | engine::gui::MessageDialogFlag::info_icon;
    engine::gui::MessageDialog::show_modal(application_name, "No properties available", &buttons);
    return false;
}

bool SpecialTrackPropertiesCommand::edit_transfer_table(TransferTableSpecialTrack& transfer_table) {
    auto const mode = transfer_table.transfer_mode;
    auto& special_track = transfer_table;
    auto& previous = previous_transfer_table_settings;
    previous.table_length = transfer_table.table_length;
    previous.lane_spacing = transfer_table.lane_spacing;
    previous.wait_before_drop = transfer_table.wait_before_drop;
    previous.wait_after_drop = transfer_table.wait_after_drop;
    previous.drop_angle = transfer_table.drop_angle;
    previous.plug_count = static_cast<std::uint32_t>(transfer_table.table_state_count);
    previous.transfer_count = static_cast<std::uint32_t>(transfer_table.configured_entry_state);
    previous.display_structure = transfer_table.display_structure;
    previous_name.assign(special_track.name());
    previous_position = special_track.placement_position;
    previous_rotation = special_track.placement_rotation;
    previous_switch_time = special_track.switch_time;
    previous_locked = special_track.locked;
    PropertiesScope local;
    local.value.name.assign(previous_name);
    local.value.position = unit_system()->position_to_unit(previous_position);
    local.value.rotation = engine::degrees(previous_rotation);
    local.value.switch_time = previous_switch_time;
    local.value.locked = previous_locked;
    previous_state = special_track.state;
    if (mode == SpecialTrackType::tilt_track) {
        return edit_tilt_element(local.value);
    }
    return edit_transfer_table_dialog(local.value);
}

bool SpecialTrackPropertiesCommand::edit_switch_track(SwitchTrackSpecialTrack& switch_track) {
    auto& special_track = switch_track;
    auto* const track_style = special_track.owner_coaster->style->track_style.get();
    previous_switch_style = {
        .default_track = switch_track.default_track,
        .mirrored = switch_track.mirrored,
        .motion = switch_track.motion,
        .display_structure = switch_track.display_structure,
    };
    previous_name.assign(special_track.name());
    previous_state = special_track.state;
    previous_position = special_track.placement_position;
    previous_rotation = special_track.placement_rotation;
    previous_switch_time = special_track.switch_time;
    previous_locked = special_track.locked;
    auto* const created = new SwitchTrackDialog();
    engine::IntrusivePointer<SwitchTrackDialog> const dialog{created};
    auto const& parameters = track_style->special_tracks;
    created->can_shift_left_right = parameters.can_switch_track_shift_left_right;
    created->can_shift_others = parameters.can_switch_track_shift_others;
    created->can_rotate_left_right_horizontal = parameters.can_switch_track_rotate_left_right_horz;
    created->can_rotate_left_right_vertical = parameters.can_switch_track_rotate_left_right_vert;
    created->can_rotate_others_vertical = parameters.can_switch_track_rotate_others_vert;
    created->can_rotate_others_horizontal = parameters.can_switch_track_rotate_others_horz;
    auto& properties = created->properties;
    properties.name.assign(previous_name);
    properties.position = unit_system()->position_to_unit(previous_position);
    properties.switch_time = previous_switch_time;
    properties.locked = previous_locked;
    created->display_structure = previous_switch_style.display_structure;
    properties.rotation = engine::degrees(previous_rotation);
    created->default_track = previous_switch_style.default_track + 1;
    created->direction = previous_switch_style.mirrored;
    created->current_track = previous_state + 1;
    created->style = previous_switch_style.motion;
    if (created->run_modal() != engine::gui::DialogResult::accepted) {
        return false;
    }
    name.assign(properties.name);
    position = unit_system()->position_from_unit(properties.position);
    rotation = engine::radians(properties.rotation);
    switch_time = properties.switch_time;
    locked = properties.locked;
    switch_style.display_structure = static_cast<std::int8_t>(created->display_structure);
    state = created->current_track - 1;
    switch_style.default_track = created->default_track - 1;
    switch_style.mirrored = created->direction;
    switch_style.motion = created->style;
    return true;
}

bool SpecialTrackPropertiesCommand::apply_switch_track(NLCoaster* coaster, SwitchTrackSpecialTrack& switch_track) {
    auto& special_track = switch_track;
    special_track.set_name(name);
    special_track.set_placement(position, rotation);
    switch_track.set_style(switch_style);
    special_track.set_state(state, true);
    special_track.set_switch_time(switch_time);
    special_track.locked = locked;
    return finish_property_change(coaster);
}

SpecialTrackPropertiesCommand::SpecialTrackPropertiesCommand(Park* owner, std::int32_t new_coaster_index, std::int32_t new_special_track_index)
    : ParkCommand(owner), coaster_index(new_coaster_index), special_track_index(new_special_track_index) {
    set_name("Special Track Properties");
}

bool SpecialTrackPropertiesCommand::execute(engine::JobState* job_state) {
    auto coaster_reference = park->retain_coaster(coaster_index);
    auto* const coaster = coaster_reference.get();
    auto* const special_track = coaster->special_track_at_index(special_track_index);
    if (special_track == nullptr) {
        if (!first_execution) {
            return finish_property_change(coaster);
        }
        first_execution = false;
        return reject_missing_properties();
    }
    auto* const transfer_table = const_cast<TransferTableSpecialTrack*>(special_track->as_transfer_table_special_track());
    auto* const switch_track = const_cast<SwitchTrackSpecialTrack*>(special_track->as_switch_track());
    if (!first_execution) {
        if (transfer_table != nullptr) {
            return apply_transfer_table(job_state, coaster, *transfer_table);
        }
        if (switch_track != nullptr) {
            return apply_switch_track(coaster, *switch_track);
        }
        return finish_property_change(coaster);
    }
    first_execution = false;
    if (transfer_table != nullptr) {
        if (!edit_transfer_table(*transfer_table)) {
            return false;
        }
        return apply_transfer_table(job_state, coaster, *transfer_table);
    }
    if (switch_track == nullptr) {
        return reject_missing_properties();
    }
    if (!edit_switch_track(*switch_track)) {
        return false;
    }
    return apply_switch_track(coaster, *switch_track);
}
}
