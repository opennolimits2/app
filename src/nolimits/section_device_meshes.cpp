#include "nolimits/section_device_meshes.hpp"

#include "engine/file.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "engine/string_tools.hpp"
#include "nolimits/anti_rollback_device.hpp"
#include "nolimits/chain_device.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_intern.hpp"
#include "nolimits/coaster_style_settings.hpp"
#include "nolimits/device.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/paths.hpp"
#include "nolimits/section.hpp"
#include "nolimits/station_platform_device.hpp"
#include "nolimits/station_seat_locker_device.hpp"
#include "nolimits/structure_frame.hpp"
#include "nolimits/track_segment_build.hpp"
#include "nolimits/warning_flag_scope.hpp"

#include <memory>
#include <string>
#include <vector>

namespace nolimits {

void resolve_model_file_path(engine::FilePath* path, bool include_nlpm_variants) {
    std::string extension;
    path->get_extension(extension);
    if (!engine::is_blank(extension.c_str())) {
        return;
    }
    auto try_extension = [&](char const* candidate) {
        path->append(candidate);
        if (engine::File::path_exists(*path)) {
            return true;
        }
        path->remove_extension();
        return false;
    };
    if (include_nlpm_variants) {
        if (try_extension(".nlpm") || try_extension(".nlpmx")) {
            return;
        }
    }
    for (auto const* candidate : {".gltf", ".glb", ".dae", ".3ds", ".lws", ".lwo"}) {
        if (try_extension(candidate)) {
            return;
        }
    }
}

void CoasterIntern::build_section_device_meshes(engine::JobState* job_state, PathTable* table, Track const* track, NLSection const* section,
                                                  TrackAttachmentCollection const* collection) {
    engine::FilePath path;
    auto* const coaster = owner_coaster;
    auto* const style = coaster->style.get();
    auto step = job_state->begin_progress_step(4);
    step.set(1, nullptr);
    build_section_segment_meshes(job_state, table, track, section, collection);
    step.set(1, nullptr);
    step.set(1, nullptr);
    auto* const chain = section->chain.get();
    if (chain != nullptr) {
        build_chain_mesh(job_state, table, track, section, chain);
    }
    auto* const anti_rollback = section->anti_rollback.get();
    if (chain != nullptr || anti_rollback != nullptr) {
        if (anti_rollback != nullptr && !anti_rollback->active) {
            build_antiroll_meshes(job_state, table, track, section);
        }
        build_base_plate_meshes(job_state, table, track, section);
    }
    step.set(1, nullptr);
    if (section->settings.type != SectionType::station) {
        return;
    }
    if (section->settings.station_display == StationBuildingOption::hide_all) {
        return;
    }
    auto* const platform = section->platform.get();
    if (platform != nullptr) {
        auto const section_length = section->SectionOrSegment::length(TrackTrace::center);
        std::vector<StationPlatformPart> parts;
        style->station_platform_parts(coaster->train_setup().cars_per_train, parts);
        for (auto const& part : parts) {
            if (part.object_path.text.empty()) {
                continue;
            }
            path.assign(part.object_path);
            resolve_model_file_path(&path, true);
            auto const offset = section_length * 0.5 + part.distance_offset;
            auto const position = section->advance_from_start(TrackTrace::center, false, offset, 0.0);
            engine::Matrix4x3rm<float> frame;
            track->single_precision_frame_at_distance(TrackTrace::center, position, true, frame);
            WarningFlagScope warning_scope(job_state->content().errors_as_warnings);
            CoasterStyleSettings settings = coaster->style_settings;
            auto* const segmentation = track->segmentation();
            auto const coordinate = track->step_coord_from_distance(TrackTrace::center, position);
            if (auto* const segment = segmentation->segment_at(coordinate)) {
                segment->settings.apply_overrides(&settings);
            }
            if (part.removes_roll) {
                remove_frame_roll(frame);
            }
            frame *= part.transform;
            ModuleEntry options;
            options.new_specular = style->new_specular;
            build_device_part_mesh(job_state, table, track, platform, &path, &frame, &settings, 1.0f, 0, 0,
                                   &options);
        }
        if (platform->is_required()) {
            platform->set_position_to_end(false);
            platform->lower_platform_object.assign(style->station.lower_platform_object);
            platform->lower_platform_offset = style->station.lower_platform_offset;
            platform->raise_platform_object.assign(style->station.raise_platform_object);
            platform->raise_platform_offset = style->station.raise_platform_offset;
        }
    }
    auto* const seat_locker = section->seat_locker.get();
    if (seat_locker == nullptr) {
        return;
    }
    auto const section_length = section->SectionOrSegment::length(TrackTrace::center);
    std::vector<StationSeatLockerPart> parts;
    style->station_seat_locker_parts(coaster->train_setup().cars_per_train, parts);
    for (auto const& part : parts) {
        if (part.object_path.text.empty()) {
            continue;
        }
        path.assign(part.object_path);
        resolve_model_file_path(&path, true);
        auto const offset = section_length * 0.5 + part.distance_offset;
        auto const position = section->advance_from_start(TrackTrace::center, false, offset, 0.0);
        engine::Matrix4x3rm<float> frame;
        track->single_precision_frame_at_distance(TrackTrace::center, position, true, frame);
        WarningFlagScope warning_scope(job_state->content().errors_as_warnings);
        CoasterStyleSettings settings = coaster->style_settings;
        auto* const segmentation = track->segmentation();
        auto const coordinate = track->step_coord_from_distance(TrackTrace::center, position);
        if (auto* const segment = segmentation->segment_at(coordinate)) {
            segment->settings.apply_overrides(&settings);
        }
        ModuleEntry options;
        options.new_specular = style->new_specular;
        auto part_frame = frame * part.transform;
        build_device_part_mesh(job_state, table, track, seat_locker, &path, &part_frame, &settings, 1.0f, 0,
                               0, &options);
    }
    if (seat_locker->is_required()) {
        seat_locker->raised_seats_object.assign(style->station.raised_seats_object);
        seat_locker->lowered_seats_object.assign(style->station.lowered_seats_object);
        seat_locker->reset_scene_object_time(true);
    }
}

}
