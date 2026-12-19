#include "nolimits/band_m_track_style.hpp"

#include "engine/allege.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/file_path.hpp"
#include "engine/pixel_format.hpp"
#include "engine/scalar_math.hpp"
#include "engine/shared_resource.hpp"
#include "engine/shared_resource_key.hpp"
#include "engine/texture.hpp"
#include "engine/texture_load_options.hpp"
#include "nolimits/box_spine_settings.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style_settings.hpp"
#include "nolimits/edit_object_matrix_stack.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/section.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/slot_module_lists.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>

namespace nolimits {
std::uint8_t BandMTrackStyle::current_kind(std::int32_t slot, bool mirrored) {
    switch (slot) {
    case BandMTrackStyle::MEDIUM_BOX_SLOT:
        return 4;
    case BandMTrackStyle::LARGE_BOX_SLOT:
        return 5;
    case BandMTrackStyle::DEFAULT_SLOT:
        return !mirrored ? 3 : 2;
    case BandMTrackStyle::CHAIN_LIFT_SLOT:
        return !mirrored ? 6 : 1;
    case BandMTrackStyle::WING_CHAIN_LIFT_SLOT:
        return !mirrored ? 7 : 1;
    default:
        return 1;
    }
}

std::uint8_t BandMTrackStyle::neighbor_kind(std::int32_t slot, bool mirrored) {
    if (slot == -1) {
        return 0;
    }
    if (slot == BandMTrackStyle::STANDARD_BOX_SLOT) {
        return 1;
    }
    return current_kind(slot, mirrored);
}

std::uint8_t BandMTrackStyle::override_kind(bool mirrored, TrackStyleId track_style_id) {
    if (mirrored) {
        return 2;
    }
    return track_style_id == TrackStyleId::band_m_wing ? 6 : 3;
}

std::uint8_t BandMTrackStyle::shift_kind(TrackStyleId track_style_id) {
    return track_style_id != TrackStyleId::band_m_wing ? 2 : 1;
}

void BandMTrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                             TrackSegmentBuildContext* context, double piece_length, double piece_start, double piece_end,
                                             double accumulated_length) const {
    auto const scale = segment->tie_spacing_factor();
    auto const segment_spacing = static_cast<float>(scale * 1.2);
    BoxSpineSettings settings = {};
    settings.inverted = core.inverted;
    auto const track_width = static_cast<float>(core.track_width);
    add_segment_meshes(job_state, table, segment, context, &settings, piece_length, piece_start, piece_end, accumulated_length, 0.06985f,
                       track_width, segment_spacing, false);
}

BandMTrackStyle::SpineCenterOffset BandMTrackStyle::spine_center_offset(std::int32_t slot) const {
    switch (slot) {
    case MEDIUM_BOX_SLOT:
        return {.offset = -0.98};
    case LARGE_BOX_SLOT:
        return {.offset = -1.38};
    case DEFAULT_SLOT:
        return {.offset = style_id == TrackStyleId::band_m_wing ? -0.7f : -1.1f, .fixed = true};
    case CHAIN_LIFT_SLOT:
        return {.offset = -0.74};
    case WING_CHAIN_LIFT_SLOT:
        return {.offset = -1.03};
    default:
        return {.offset = -0.7};
    }
}

engine::Vector3<double> BandMTrackStyle::center_offset_at(CenterOffsetRequest const& request) const {
    auto const pieces = piece_count(request.current_slot, request.segment_length);
    auto piece_length = piece_spacing(request.current_slot);
    if (pieces != 0) {
        piece_length = request.segment_length / pieces;
    }
    auto current = spine_center_offset(request.current_slot);
    if (!current.fixed) {
        SpineCenterOffset previous = {.offset = current.offset};
        if (request.previous_slot != -1) {
            previous = spine_center_offset(request.previous_slot);
        }
        auto next_fixed = false;
        if (request.next_slot != -1) {
            next_fixed = spine_center_offset(request.next_slot).fixed;
        }
        auto const half_piece_length = piece_length * 0.5;
        auto const standard_offset = spine_center_offset(STANDARD_BOX_SLOT).offset;
        auto const neighbor_offset = std::max(previous.offset, current.offset);
        auto const distance_to_end = request.segment_length - request.distance_into_segment;
        auto const near_start = request.distance_into_segment < distance_to_end;
        auto const neighbor_slot = near_start ? request.previous_slot : request.next_slot;
        if (neighbor_slot != request.current_slot) {
            auto const ratio = (near_start ? request.distance_into_segment : distance_to_end) / half_piece_length;
            auto const weight = ratio > 0.0 ? std::min(ratio, 1.0) : 0.0;
            auto const weighted_current = weight * current.offset;
            auto const neighbor_fixed = near_start ? previous.fixed : next_fixed;
            current.offset = (neighbor_fixed ? standard_offset : neighbor_offset) * (1.0 - weight) + weighted_current;
        }
    }
    return {.x = 0, .y = !core.inverted ? current.offset : -current.offset, .z = 0};
}

engine::Vector3<double> BandMTrackStyle::center_offset(Segment const*, std::int32_t) const {
    ASSERT(false);
}

bool BandMTrackStyle::tube_spine(Segment const* segment) const {
    if (segment == nullptr) {
        return false;
    }
    auto const slot = mapped_slot(segment);
    return slot >= DEFAULT_SLOT && slot <= WING_CHAIN_LIFT_SLOT;
}

std::int32_t BandMTrackStyle::has_feature(std::int32_t kind, Segment const* segment) const {
    if (kind == 6) {
        return tube_spine(segment) ? 1 : 0;
    }
    return kind == 4 ? 1 : 0;
}

void BandMTrackStyle::copy_mode_value(CoasterStyleSettings* settings, Segment const* segment, bool exact_modes_only) const {
    auto const mode = segment->settings.overrides_spine_color_scheme ? static_cast<std::uint32_t>(segment->settings.spine_color_scheme)
                                                                     : static_cast<std::uint32_t>(settings->spine_color_scheme);
    if (exact_modes_only) {
        if ((mode & 0xfe) != 2) {
            return;
        }
    } else if ((mode & 0xff) - 1 > 3) {
        return;
    }
    settings->main_color = settings->tie_color;
}

void BandMTrackStyle::build_tie_step(TrackMeshContext const* context) const {
    auto const* const options = static_cast<CrossTieParams const*>(context->options);
    auto const at_piece_start = context->at_piece_start;
    auto starts_piece = at_piece_start;
    auto lowered = true;
    if (options->current_lowered == 0) {
        if (at_piece_start && options->previous_lowered) {
            starts_piece = true;
        } else {
            lowered = context->at_piece_end && options->next_lowered;
        }
    }
    auto const at_start = starts_piece;
    auto const at_end = context->at_piece_end;
    auto const open_start = context->open_start;
    auto const at_open_end = at_end && context->open_end;
    build_cross_ties(context, at_start, at_end, at_start && open_start, at_open_end, lowered, options->lift, options->lift_every_step,
                     (context->step_index & 1) != 0, options);
}

std::shared_ptr<engine::Texture> BandMTrackStyle::pattern_texture(CoasterStyleSettings const* settings, std::int32_t enabled) const {
    std::shared_ptr<engine::Texture> result;
    engine::ScopedSharedResourceKey scoped;
    std::array<std::uint32_t, 8> pattern = {};
    auto const first = settings->tie_color;
    auto const second = settings->main_color;
    auto const mode = static_cast<std::uint32_t>(static_cast<std::uint8_t>(settings->spine_color_scheme)) - 1;
    if (mode > 3) {
        pattern[0] = second;
        pattern[1] = second;
        pattern[2] = second;
        pattern[3] = second;
        pattern[4] = second;
        pattern[5] = second;
        if (enabled != 1) {
            return result;
        }
        pattern[6] = first;
        pattern[7] = first;
        if (second == first) {
            return result;
        }
    } else {
        auto low = second;
        auto high = second;
        if (mode == 0) {
            pattern[0] = second;
        } else if (mode == 1) {
            pattern[0] = first;
        } else if (mode == 2) {
            pattern[0] = first;
            low = first;
        } else {
            pattern[0] = second;
            low = first;
            high = first;
        }
        pattern[1] = low;
        pattern[2] = low;
        pattern[3] = high;
        pattern[4] = high;
        pattern[5] = low;
        pattern[6] = first;
        pattern[7] = first;
        if (second == first) {
            return result;
        }
    }
    engine::build_shared_resource_key(scoped.key, band_m_pattern_texture_resource_class(), sizeof(pattern), pattern.data());
    if (auto cached = engine::get_shared_texture(scoped.key); cached != nullptr) {
        return cached;
    }
    engine::BitmapSize const size = {.width = 8, .height = 1};
    auto flags = engine::TextureFlag::srgb | engine::TextureFlag::no_resize | engine::TextureFlag::no_compress | engine::clamped_texture_flags |
                 engine::TextureFlag::point_filter;
    result = engine::create_bitmap_texture(&size, engine::PixelFormat::rgbx8, &flags, engine::PixelFormat::rgba8,
                                         pattern.data(), 8);
    if (result != nullptr) {
        engine::register_shared_resource(scoped.key, result);
    }
    return result;
}

void BandMTrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    engine::FilePath const path("base:data/coasterstyles/bandm/bmbrake");
    auto& entry = info->lists.add_module(path);
    if (core.inverted) {
        entry.transform.set_rotation_around_z(engine::radians(180.0f));
    }
    apply_brake_consts(info, "bm", FIRST_BRAKE_TYPE_NAME);
}

void BandMTrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const* request) const {
    auto& entry = info->lists.module_lists.modules.emplace_back();
    if (core.inverted) {
        entry.transform.set_rotation_around_z(engine::radians(180.0f));
    }
    char const* type_name = nullptr;
    if (request->section_settings->type == SectionType::lift) {
        engine::FilePath path("base:data/coasterstyles/bandm/bmlaunchtires");
        entry.path.assign_moved(path);
        type_name = "transporta2";
    } else {
        engine::FilePath path("base:data/coasterstyles/bandm/BMfrictiontires_v2");
        entry.path.assign_moved(path);
        type_name = "transporta";
    }
    apply_transport_consts(info, "bm", type_name);
}

void BandMTrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    auto& entry = info->lists.add_eddy_brake_module();
    if (core.inverted) {
        entry.transform.set_rotation_around_z(engine::radians(180.0f));
    }
    apply_brake_consts(info, "bm", "brakeb");
}

void BandMTrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    auto& entry = info->lists.add_eddy_brake_module();
    if (core.inverted) {
        entry.transform.set_rotation_around_z(engine::radians(180.0f));
    }
    apply_transport_consts(info, "bm", "transportb");
}

void BandMTrackStyle::add_slot_edit_objects(EditObjectMatrixStack* stack, std::int32_t) const {
    auto const* const first_rail = &rail_points[0];
    auto const* const second_rail = &rail_points[1];
    auto const* const third_rail = &rail_points[2];
    engine::Vector2<float> const lowered = {.x = third_rail->x + (-0.2f), .y = third_rail->y + 0.0f};
    engine::Vector2<float> const raised = {.x = third_rail->x + 0.2f, .y = lowered.y};
    stack->add_line(first_rail, &lowered);
    stack->add_line(&lowered, third_rail);
    stack->add_line(third_rail, &raised);
    stack->add_line(&raised, second_rail);
}

void BandMTrackStyle::rotate_when_inverted(ModuleEntry& entry) const {
    if (core.inverted) {
        entry.transform.set_rotation_around_z(engine::radians(180.0f));
    }
}

BandMTrackStyle::BandMTrackStyle(TrackStyleId track_style_id) : TrackStyle(track_style_id, 1.2191999999999998) {
    auto offset = -0.35f;
    if (track_style_id == TrackStyleId::band_m_inverted) {
        load_style_file(engine::FilePath("bandm_inverted/trackstyle.xml"));
        special_tracks.swing_switch_catwalk = true;
        offset = 0.35f;
    } else if (track_style_id == TrackStyleId::band_m_flyer) {
        load_style_file(engine::FilePath("bandm_flyer/trackstyle.xml"));
        special_tracks.swing_switch_catwalk = true;
        offset = 0.35f;
    } else {
        load_style_file(engine::FilePath("bandm_sitdown/trackstyle.xml"));
    }
    core.spine_open_end_margin = 0.04;
    rail_points[0] = {.x = static_cast<float>(core.track_width * -0.5), .y = 0.0f};
    rail_points[1] = {.x = static_cast<float>(core.track_width * 0.5), .y = 0.0f};
    rail_points[2] = {.x = 0.0f, .y = offset};
    core.reset_spine_types();
    core.set_spine_type(0, "Standard Box")->weight = 1.2f;
    core.set_spine_type(1, "Medium Box")->weight = 1.2f;
    core.set_spine_type(2, "Large Box")->weight = 1.2f;
    core.set_spine_type(3, "I-Beam")->weight = 1.2f;
    core.reset_object_paths();
    core.set_spine_color_scheme(0, "Plain");
    core.set_spine_color_scheme(1, "Top accented");
    core.set_spine_color_scheme(2, "Top/Bottom accented");
    core.set_spine_color_scheme(3, "Stripe");
    core.set_spine_color_scheme(4, "Bottom accented");
}
}
