#include "nolimits/switch_track_fork_special_track.hpp"

#include "engine/game_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "engine/model.hpp"
#include "engine/moving_object.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/branch_track.hpp"
#include "nolimits/catwalk_railing.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_intern.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/coaster_style_settings.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_connection.hpp"
#include "nolimits/special_track_parameters.hpp"
#include "nolimits/support_free_nodes.hpp"
#include "nolimits/switch_track_merge_special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_style.hpp"

#include <vector>

namespace nolimits {

struct SwitchObjectChoice {
    engine::FilePath path;
    bool rotate_around_z = false;
    bool mirror_option = false;
    bool invert_animation = false;

    void choose(engine::FilePath const& chosen, bool rotate, bool mirror, bool invert) {
        path.assign(chosen);
        rotate_around_z = rotate;
        mirror_option = mirror;
        invert_animation = invert;
    }

    void choose_switch_object(SwitchTrackSpecialTrack const& switch_track, SpecialTrackParameters const& parameters);
};

void choose_horizontal_single_right(SwitchObjectChoice& choice, SpecialTrackParameters const& parameters) {
    choice.choose(parameters.horz_single_right_switch_object, false, parameters.mirrored, true);
}

void choose_horizontal_single_left(SwitchObjectChoice& choice, SpecialTrackParameters const& parameters) {
    choice.choose(parameters.horz_single_left_switch_object, false, false, false);
}

void choose_vertical_fork_side(SwitchObjectChoice& choice, SpecialTrackParameters const& parameters) {
    if (!parameters.vert_switch_objects_inverted) {
        choice.choose(parameters.vert_single_right_switch_object, false, false, true);
        return;
    }
    choice.choose(parameters.vert_single_left_switch_object, true, false, false);
}

void choose_vertical_merge_side(SwitchObjectChoice& choice, SpecialTrackParameters const& parameters) {
    if (!parameters.vert_switch_objects_inverted) {
        choice.choose(parameters.vert_single_left_switch_object, false, false, false);
        return;
    }
    choice.choose(parameters.vert_single_right_switch_object, true, false, true);
}

template <void (*fork_choice)(SwitchObjectChoice&, SpecialTrackParameters const&), void (*merge_choice)(SwitchObjectChoice&, SpecialTrackParameters const&)>
void choose_by_special_track_type(SwitchObjectChoice& choice, SpecialTrackParameters const& parameters, NLSpecialTrack const& special_track) {
    if (special_track.as_fork_special_track() != nullptr) {
        fork_choice(choice, parameters);
        return;
    }
    if (special_track.as_merge_special_track() != nullptr) {
        merge_choice(choice, parameters);
    }
}

void SwitchObjectChoice::choose_switch_object(SwitchTrackSpecialTrack const& switch_track, SpecialTrackParameters const& parameters) {
    auto const mirrored = switch_track.mirrored;
    auto const& special_track = switch_track;
    if (switch_track.motion == SwitchMotion::swing) {
        if (mirrored == SwitchTrackSides::left_and_right) {
            choose(parameters.horz_dual_switch_object, parameters.horz_dual_switch_object_inverted, false, false);
        } else if (mirrored == SwitchTrackSides::straight_and_right) {
            choose_by_special_track_type<choose_horizontal_single_right, choose_horizontal_single_left>(*this, parameters, special_track);
        } else if (mirrored == SwitchTrackSides::straight_and_left) {
            choose_by_special_track_type<choose_horizontal_single_left, choose_horizontal_single_right>(*this, parameters, special_track);
        }
        return;
    }
    if (switch_track.motion != SwitchMotion::roll) {
        return;
    }
    if (mirrored == SwitchTrackSides::left_and_right) {
        choose(parameters.vert_dual_switch_object, parameters.vert_switch_objects_inverted, false, false);
    } else if (mirrored == SwitchTrackSides::straight_and_right) {
        choose_by_special_track_type<choose_vertical_fork_side, choose_vertical_merge_side>(*this, parameters, special_track);
    } else if (mirrored == SwitchTrackSides::straight_and_left) {
        choose_by_special_track_type<choose_vertical_merge_side, choose_vertical_fork_side>(*this, parameters, special_track);
    }
}

void SwitchTrackSpecialTrack::build_branch_objects(engine::JobState* job_state, PathTable* table, CoasterIntern* intern) {
    if (owner_coaster == nullptr || owner_coaster->style == nullptr) {
        return;
    }
    engine::IntrusivePointer<engine::Entity> entity;
    SwitchObjectChoice choice;
    auto* const track_style = owner_coaster->style->track_style.get();
    choice.choose_switch_object(*this, track_style->special_tracks);
    if (motion == SwitchMotion::swing && mirrored == SwitchTrackSides::left_and_right && track_style->special_tracks.swing_switch_catwalk) {
        build_catwalk_railing(job_state, table, intern);
    }
    auto& path = choice.path;
    if (!path.text.empty()) {
        if (path.text[0] != '/' && path.protocol_separator() == -1) {
            engine::FilePath base = owner_coaster->style->track_style->core.data_folder;
            base.append_path(path);
            path.assign(base);
        }
        CoasterStyleSettings settings;
        auto frame = engine::Matrix4x3rm<float>::identity();
        std::vector<engine::IntrusivePointer<engine::GameObject>> extra_objects;
        auto* const coaster = owner_coaster;
        auto* const park = coaster != nullptr ? coaster->park : nullptr;
        if (coaster != nullptr) {
            settings.assign(coaster->style_settings);
        }
        if (park != nullptr) {
            ModuleEntry options;
            options.new_specular = coaster->style->new_specular;
            options.mirrored = choice.mirror_option;
            entity = intern->build_device_part_entity(job_state, table, park, &path, &frame, &settings, 0, 1.0f, 0, &options, &extra_objects);
        }
        if (entity.get() != nullptr) {
            auto* const object = static_cast<engine::GameObject*>(entity.get());
            animated_object_reversed = false;
            engine::convert(NLSpecialTrack::frame, frame);
            frame.translate_locally(static_cast<float>(pivot.x), static_cast<float>(pivot.y), static_cast<float>(pivot.z));
            if (as_merge_special_track() != nullptr) {
                frame.rotate_locally_around_y(engine::radians(180.0f));
                animated_object_reversed = !animated_object_reversed;
            }
            if (choice.rotate_around_z) {
                frame.rotate_locally_around_z(engine::radians(180.0f));
                animated_object_reversed = !animated_object_reversed;
            }
            if (choice.invert_animation) {
                animated_object_reversed = !animated_object_reversed;
            }
            auto* const model = static_cast<engine::MovingObject*>(object)->model.get();
            if (model != nullptr) {
                double minimum;
                double maximum;
                if (static_cast<engine::Model const*>(model)->time_range(&minimum, &maximum)) {
                    animated_object_time_scale = static_cast<float>(maximum);
                } else {
                    animated_object_time_scale = 0.0f;
                }
                if (animated_object_reversed) {
                    static_cast<engine::MovingObject*>(object)->set_animation_time(static_cast<double>(animated_object_time_scale));
                }
            }
            place_hosted_object(object, frame);
            for (auto const& extra : extra_objects) {
                if (extra != nullptr) {
                    place_hosted_object(extra.get(), frame);
                }
            }
        }
    }
    if (entity.get() != static_cast<engine::Entity*>(animated_object.get())) {
        animated_object = engine::IntrusivePointer<engine::GameObject>::retained(static_cast<engine::GameObject*>(entity.get()));
    }
    update_branch_hosted_objects();
}

void SwitchTrackSpecialTrack::build_catwalk_railing(engine::JobState* job_state, PathTable* table, CoasterIntern* intern) const {
    CoasterStyleSettings settings;
    settings.assign(owner_coaster->style_settings);
    for (auto const& branch : branch_tracks) {
        auto const& segment_settings = branch->segment_section.segment.settings;
        if (!segment_settings.left_catwalk && !segment_settings.right_catwalk) {
            continue;
        }
        if (segment_settings.overrides_catwalk_color) {
            settings.catwalk_color = segment_settings.catwalk_color;
        }
        if (segment_settings.overrides_handrails_color) {
            settings.handrails_color = segment_settings.handrails_color;
        }
        auto const* const coaster = intern->owner_coaster;
        if (coaster == nullptr) {
            return;
        }
        CatwalkRailingFrames frames;
        if (!catwalk_railing_frames(coaster->heartline_offset(coaster->style.get()), frames)) {
            return;
        }
        CatwalkRailingBuilder const builder = {.job_state = job_state,
                                               .intern = intern,
                                               .table = table,
                                               .catwalk = &owner_coaster->style->other_catwalk,
                                               .settings = &settings};
        builder.build(frames, segment_settings.transparent_catwalks);
        return;
    }
}

engine::Matrix4x3rm<float> SwitchTrackSpecialTrack::heartline_connection_frame(std::vector<SpecialTrackConnection> const& connections, std::int32_t index,
                                                                               engine::Vector2<double> const& heartline_offset) const {
    engine::Matrix4x3rm<double> connection;
    write_connection_frame(connections, index, connection);
    engine::Matrix4x3rm<float> result;
    engine::convert(connection, result);
    result.translate_locally(-static_cast<float>(heartline_offset.x), -static_cast<float>(heartline_offset.y), 0.0f);
    return result;
}

engine::Matrix4x3rm<float> SwitchTrackSpecialTrack::catwalk_frame_on_track(BaseTrack const* track, double margin, bool from_track_end,
                                                                           engine::Matrix4x3rm<float> const& fallback, float fallback_shift) {
    if (track != nullptr) {
        auto const length = track->trace_length(TrackTrace::center);
        if (length >= margin) {
            auto const distance = from_track_end ? length - margin : margin;
            engine::Matrix4x3rm<float> frame;
            track->single_precision_frame_at(TrackTrace::center, true, &frame, track->step_coord_from_distance(TrackTrace::center, distance, nullptr, nullptr));
            return frame;
        }
    }
    auto frame = fallback;
    frame.translate_locally(0.0f, 0.0f, fallback_shift);
    return frame;
}

bool SwitchTrackSpecialTrack::catwalk_railing_frames(engine::Vector2<double> const& heartline_offset, CatwalkRailingFrames& frames) const {
    if (as_fork_special_track() != nullptr) {
        if (previous_connections.size() != 1 || next_connections.size() != 2) {
            return false;
        }
        frames.entry = heartline_connection_frame(previous_connections, 0, heartline_offset);
        auto const first_connection = heartline_connection_frame(next_connections, 0, heartline_offset);
        auto const second_connection = heartline_connection_frame(next_connections, 1, heartline_offset);
        auto const* const first_track = next_connections[0].track;
        auto const* const second_track = next_connections[1].track;
        frames.first_branch_near = catwalk_frame_on_track(first_track, 2.0, false, first_connection, -2.0f);
        frames.first_branch_far = catwalk_frame_on_track(first_track, 3.0, false, frames.first_branch_near, -1.0f);
        frames.second_branch_near = catwalk_frame_on_track(second_track, 2.0, false, second_connection, -2.0f);
        frames.second_branch_far = catwalk_frame_on_track(second_track, 3.0, false, frames.second_branch_near, -1.0f);
        return true;
    }
    if (as_merge_special_track() == nullptr) {
        return false;
    }
    if (previous_connections.size() != 2 || next_connections.size() != 1) {
        return false;
    }
    frames.entry = heartline_connection_frame(next_connections, 0, heartline_offset);
    auto const second_connection = heartline_connection_frame(previous_connections, 0, heartline_offset);
    auto const first_connection = heartline_connection_frame(previous_connections, 1, heartline_offset);
    auto const* const first_track = previous_connections[1].track;
    auto const* const second_track = previous_connections[0].track;
    frames.first_branch_near = catwalk_frame_on_track(first_track, 2.0, true, first_connection, 2.0f);
    frames.first_branch_far = catwalk_frame_on_track(first_track, 3.0, true, frames.first_branch_near, 1.0f);
    frames.second_branch_near = catwalk_frame_on_track(second_track, 2.0, true, second_connection, -2.0f);
    frames.second_branch_far = catwalk_frame_on_track(second_track, 3.0, true, frames.second_branch_near, 1.0f);
    for (auto* const frame : {&frames.entry, &frames.first_branch_near, &frames.first_branch_far, &frames.second_branch_near, &frames.second_branch_far}) {
        frame->rotate_locally_around_y(engine::radians(180.0f));
    }
    return true;
}
}
