#include "nolimits/switch_track_special_track.hpp"

#include "engine/game_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/moving_object.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/branch_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_commands.hpp"
#include "nolimits/command.hpp"
#include "nolimits/park.hpp"
#include "nolimits/section.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_parameters.hpp"
#include "nolimits/switch_sound_slot.hpp"
#include "nolimits/switch_sounds.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_trigger_listener.hpp"
#include "nolimits/train.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
void SwitchTrackSpecialTrack::request_selected_state(std::int32_t requested) {
    if ((state_one_selected && requested == 0) || (state_zero_selected && requested == 1)) {
        set_state(requested, false);
    }
}

void SwitchTrackSpecialTrack::shift_frame(engine::Matrix4x3rm<double>& frame, double offset) {
    frame.rows = {{{1, 0, 0, offset}, {0, 1, 0, 0}, {0, 0, 1, 0}}};
}

std::int32_t SwitchTrackSpecialTrack::state_count() const {
    return 2;
}

bool SwitchTrackSpecialTrack::uses_track(Track const* track) const {
    auto const* const base_track = track->base_track;
    if (first_branch_index != -1 && branch_tracks[first_branch_index].get() == base_track) {
        return true;
    }
    if (second_branch_index != -1 && branch_tracks[second_branch_index].get() == base_track) {
        return true;
    }
    return false;
}

void SwitchTrackSpecialTrack::update_eased_position() {
    auto const linear = position;
    auto const square = linear * linear;
    auto const cube = linear * square;
    auto const blend = linear * (linear * 6.0f - 15.0f) + 10.0f;
    eased_position = cube * blend;
}

void SwitchTrackSpecialTrack::update_selection() {
    auto const target = target_state;
    state_one_selected = target == 1;
    state_zero_selected = target == 0;
    if (first_branch_index == -1 || second_branch_index == -1) {
        return;
    }
    auto const* const first_branch = track_at(first_branch_index);
    auto const* const second_branch = track_at(second_branch_index);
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
            auto const inside = range.track.base_track == first_branch || range.track.base_track == second_branch;
            if (inside ? previous_outside : previous_inside) {
                state_one_selected = false;
                state_zero_selected = false;
                return;
            }
            previous_outside = !inside;
            previous_inside = inside;
        }
        if (target != 1 && target != 0) {
            return;
        }
    }
}

void SwitchTrackSpecialTrack::update_branch_frames() {
    if (branch_tracks.size() < 2) {
        return;
    }
    auto const position = eased_position;
    auto& first = *branch_tracks[0];
    auto& second = *branch_tracks[1];
    if (motion == SwitchMotion::roll) {
        auto const remaining = static_cast<double>(1.0f - position);
        if (mirrored != SwitchTrackSides::left_and_right) {
            first.local_frame.set_rotation_around_z(angle * static_cast<double>(position));
            second.local_frame.set_rotation_around_z(remaining * -angle);
        } else {
            first.local_frame.set_rotation_around_z(static_cast<double>(position) * -angle);
            second.local_frame.set_rotation_around_z(angle * remaining);
        }
        first.local_frame.translate_globally(pivot);
        first.local_frame.translate_locally(-pivot.x, -pivot.y, -pivot.z);
        second.local_frame.translate_globally(pivot);
        second.local_frame.translate_locally(-pivot.x, -pivot.y, -pivot.z);
        return;
    }
    if (motion == SwitchMotion::swing) {
        first.local_frame.set_rotation_around_y(static_cast<double>(position) * -angle);
        first.local_frame.translate_globally(pivot);
        first.local_frame.translate_locally(-pivot.x, -pivot.y, -pivot.z);
        second.local_frame.set_rotation_around_y(angle * static_cast<double>(1.0f - position));
        second.local_frame.translate_globally(pivot);
        second.local_frame.translate_locally(-pivot.x, -pivot.y, -pivot.z);
        return;
    }
    shift_frame(first.local_frame, shift_length * static_cast<double>(-position));
    shift_frame(second.local_frame, shift_length * static_cast<double>(1.0f - position));
}

SwitchTrackSpecialTrack::SwitchTrackSpecialTrack(char const* name) : NLSpecialTrack(name) {}

void SwitchTrackSpecialTrack::apply_style_motion(engine::JobState* job, NLCommand* preceding, CoasterStyle const*, CoasterStyle const* style) {
    auto const current_motion = static_cast<std::uint8_t>(motion);
    if (current_motion > static_cast<std::uint8_t>(SwitchMotion::swing)) {
        motion = SwitchMotion::shift;
        return;
    }
    if (style == nullptr) {
        return;
    }
    auto const& allowed = style->track_style->special_tracks;
    auto const mirrored_track = mirrored != SwitchTrackSides::left_and_right;
    auto new_motion = SwitchMotion::shift;
    if (motion == SwitchMotion::shift) {
        if (mirrored_track ? allowed.can_switch_track_shift_others : allowed.can_switch_track_shift_left_right) {
            return;
        }
        auto const fallback = mirrored_track ? allowed.can_switch_track_rotate_others_horz : allowed.can_switch_track_rotate_left_right_horz;
        new_motion = fallback ? SwitchMotion::swing : SwitchMotion::roll;
    } else if (motion == SwitchMotion::roll) {
        if (mirrored_track ? allowed.can_switch_track_rotate_others_vert : allowed.can_switch_track_rotate_left_right_vert) {
            return;
        }
        auto const fallback = mirrored_track ? allowed.can_switch_track_shift_others : allowed.can_switch_track_shift_left_right;
        new_motion = !fallback ? SwitchMotion::swing : SwitchMotion::shift;
    } else {
        if (mirrored_track ? allowed.can_switch_track_rotate_others_horz : allowed.can_switch_track_rotate_left_right_horz) {
            return;
        }
        auto const fallback = mirrored_track ? allowed.can_switch_track_shift_others : allowed.can_switch_track_shift_left_right;
        new_motion = fallback ? SwitchMotion::shift : SwitchMotion::roll;
    }
    if (preceding != nullptr) {
        auto* const owner = owner_coaster;
        if (owner != nullptr && owner->park != nullptr) {
            auto* const park = owner->park;
            auto const coaster_index = park->coaster_index(owner);
            auto const special_track_index = owner->special_track_index(this);
            auto const command = create_switch_track_change_style_command(park, coaster_index, special_track_index, motion, new_motion);
            preceding->add_preceding(job, command.get());
            return;
        }
    }
    motion = new_motion;
}

void SwitchTrackSpecialTrack::apply_style(engine::JobState* job, NLCommand* preceding, CoasterStyle const* previous_style,
                                            CoasterStyle const* style) {
    apply_style_change_offset(job, preceding, previous_style, style);
    apply_style_motion(job, preceding, previous_style, style);
    if (style != nullptr) {
        refresh_for_style(style);
    }
}

void SwitchTrackSpecialTrack::set_style(SwitchTrackStyle const& style) {
    auto* const owner = owner_coaster;
    auto* const coaster_style = owner != nullptr ? owner->style.get() : nullptr;
    auto const previous_mirrored = mirrored;
    auto const previous_motion = motion;
    default_track = style.default_track;
    mirrored = style.mirrored;
    motion = style.motion;
    display_structure = style.display_structure;
    engine::JobState job;
    apply_style_motion(&job, nullptr, nullptr, coaster_style);
    if (owner_coaster != nullptr) {
        std::uint32_t const changes = 2;
        owner_coaster->add_changes(changes);
    }
    if ((previous_mirrored != mirrored || previous_motion != motion) && coaster_style != nullptr) {
        refresh_for_style(coaster_style);
    }
}

void SwitchTrackSpecialTrack::update_branch_hosted_objects() {
    NLSpecialTrack::update_branch_hosted_objects();
    auto* const object = animated_object.get();
    if (object == nullptr) {
        return;
    }
    auto const time_scale = animated_object_time_scale;
    if (time_scale == 0.0f) {
        return;
    }
    auto const eased = eased_position;
    auto const reversed_position = 1.0f - eased;
    auto const position = !animated_object_reversed ? eased : reversed_position;
    static_cast<engine::MovingObject*>(object)->set_animation_time(static_cast<double>(time_scale * position));
    object->update_hierarchy(true, false, 0);
}

void SwitchTrackSpecialTrack::update_sound_positions(bool forced) {
    if (!forced) {
        return;
    }
    update_branch_device_sound_positions();
    if (branch_tracks.size() < 2) {
        return;
    }
    for (std::size_t index = 0; index != sound_slots.size(); ++index) {
        auto* const sounds = sound_slots[index].sounds.get();
        if (sounds == nullptr) {
            continue;
        }
        auto const* const base_track = track_at(static_cast<std::int32_t>(index & 1));
        auto const coord = (index & 2) != 0 ? base_track->upper_step_coord() : StepCoord{};
        engine::Matrix4x3rm<double> frame;
        base_track->matrix_at(TrackTrace::center, coord, true, frame);
        sounds->place(frame);
    }
}

SwitchTrackSpecialTrack const* SwitchTrackSpecialTrack::as_switch_track() const {
    return this;
}

void SwitchTrackSpecialTrack::bogie_passed(NLTrackTrigger const* trigger, NLTrain*, std::int32_t, std::int32_t, std::int32_t bogie_index,
                                             std::int32_t) {
    for (auto& slot : sound_slots) {
        if (slot.trigger.get() == trigger) {
            slot.play_passing_sound(bogie_index);
            return;
        }
    }
}

SwitchTrackSpecialTrack::~SwitchTrackSpecialTrack() {
    remove_branch_trigger_listener(this);
    animated_object.reset();
    for (auto& slot : sound_slots) {
        slot.sounds.reset();
    }
    for (auto index = sound_slots.size(); index != 0; --index) {
        sound_slots[index - 1].trigger.reset();
    }
}

std::int32_t SwitchTrackSpecialTrack::entry_state() const {
    return default_track;
}

void SwitchTrackSpecialTrack::release_hosted_objects() {
    NLSpecialTrack::release_hosted_objects();
    if (animated_object != nullptr) {
        animated_object.reset();
        animated_object_time_scale = 0;
        animated_object_reversed = false;
    }
}

void SwitchTrackSpecialTrack::release_sounds() {
    release_device_sounds_and_unlock();
    for (auto& slot : sound_slots) {
        slot.sounds.reset();
    }
}

void SwitchTrackSpecialTrack::initialize_state(engine::JobState* job) {
    for (auto& slot : sound_slots) {
        if (slot.sounds == nullptr) {
            slot.sounds = std::make_unique<SwitchSounds>(job);
        }
    }
    update_sound_positions(true);
    NLSpecialTrack::initialize_state(job);
}
}
