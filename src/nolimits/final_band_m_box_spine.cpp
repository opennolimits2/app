#include "nolimits/final_band_m_box_spine.hpp"

#include "nolimits/band_m_ring_list.hpp"
#include "nolimits/box_spine_material.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/final_render_element.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/scoped_creation_mesh_builder.hpp"
#include "nolimits/step_coord.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_distance.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_sky_light.hpp"
#include "nolimits/track_tools.hpp"

#include <cmath>
#include <cstdint>

namespace nolimits {
namespace {
constexpr auto PLAIN_SEED = 0.52f;

constexpr auto TILTED_SEED = 0.647f;

constexpr auto WIDE_EXTENT = 0.9144f;

constexpr auto THIN_EXTENT = 0.7532f;

constexpr auto NARROW_EXTENT_SET = 0.92219996f;

constexpr auto NARROW_EXTENT_CLEAR = 0.8f;

constexpr auto BROAD_EXTENT_SET = 1.0912f;

constexpr auto BROAD_EXTENT_CLEAR = 1.2f;

constexpr auto INNER_OFFSET_SET = -0.225f;

constexpr auto INNER_OFFSET_CLEAR = -0.18f;

constexpr auto OUTER_OFFSET_SET = -0.13f;

constexpr auto OUTER_OFFSET_CLEAR = -0.4f;

float neighbour_extent(std::uint32_t neighbour_kind, bool unmirrored, float own_extent) {
    if (neighbour_kind > 7) {
        return unmirrored ? PLAIN_SEED : THIN_EXTENT;
    }
    if (neighbour_kind == 0) {
        return own_extent;
    }
    if (neighbour_kind == 4 || neighbour_kind == 7) {
        return unmirrored ? NARROW_EXTENT_CLEAR : NARROW_EXTENT_SET;
    }
    if (neighbour_kind == 5) {
        return unmirrored ? BROAD_EXTENT_CLEAR : BROAD_EXTENT_SET;
    }
    return unmirrored ? PLAIN_SEED : THIN_EXTENT;
}
}

void FinalBandMBoxSpine::build(void* first_source, void* second_source, Track const* track, TrackSegmentBuildContext const* context,
                                 BoxSpineSettings* settings, std::uint32_t previous_kind, std::int32_t kind, double length, double start_position,
                                 double end_position, double segment_spacing, std::uint8_t next_kind, std::int32_t level) {
    auto const local_space = settings->local_space;
    auto const with_secondary_mesh = settings->with_secondary_mesh;
    auto const mirrored = settings->mirrored;
    auto const inverted = settings->inverted;
    auto const inset = settings->inset;
    auto const ignores_skew = settings->ignores_skew;
    auto const even_segment_count = settings->even_segment_count;
    auto const track_length = track->trace_length(TrackTrace::center);
    auto const start_skew = context->start_skew;
    auto const end_skew = context->end_skew;
    auto const unmirrored = !mirrored;
    auto const kind_group = static_cast<std::uint32_t>(kind) & 0xfeU;
    auto kind_flag = true;
    float seed;
    float inner_offset;
    float outer_offset;
    float third_offset;
    float own_extent;
    float shape;
    if (kind_group == 2) {
        kind_flag = kind == 3;
        if (kind_flag) {
            settings->chamfered_profile = true;
            seed = TILTED_SEED;
        } else {
            seed = PLAIN_SEED;
        }
        outer_offset = unmirrored ? OUTER_OFFSET_CLEAR : OUTER_OFFSET_SET;
        inner_offset = unmirrored ? INNER_OFFSET_CLEAR : INNER_OFFSET_SET;
        shape = unmirrored ? seed : WIDE_EXTENT;
        third_offset = outer_offset;
        own_extent = unmirrored ? PLAIN_SEED : THIN_EXTENT;
    } else {
        if (kind_group == 6) {
            settings->chamfered_profile = true;
            seed = TILTED_SEED;
        } else {
            kind_flag = false;
            seed = PLAIN_SEED;
        }
        inner_offset = unmirrored ? INNER_OFFSET_CLEAR : INNER_OFFSET_SET;
        outer_offset = unmirrored ? OUTER_OFFSET_CLEAR : OUTER_OFFSET_SET;
        auto const wide_or_seed = unmirrored ? seed : WIDE_EXTENT;
        shape = seed;
        third_offset = 0.0f;
        if (kind == 4 || kind == 7) {
            own_extent = unmirrored ? NARROW_EXTENT_CLEAR : NARROW_EXTENT_SET;
            if (!unmirrored) {
                shape = WIDE_EXTENT;
            }
        } else if (kind == 5) {
            own_extent = unmirrored ? BROAD_EXTENT_CLEAR : BROAD_EXTENT_SET;
            if (!unmirrored) {
                shape = WIDE_EXTENT;
            }
        } else {
            own_extent = unmirrored ? PLAIN_SEED : THIN_EXTENT;
            shape = wide_or_seed;
        }
    }
    auto const previous_extent = neighbour_extent(previous_kind, unmirrored, own_extent);
    auto const next_extent = neighbour_extent(next_kind, unmirrored, own_extent);
    float sign_half;
    if (inverted != 0) {
        inner_offset = -inner_offset;
        third_offset = -third_offset;
        outer_offset = -outer_offset;
        sign_half = 0.5f;
    } else {
        sign_half = -0.5f;
    }
    auto const kind_outside_group = static_cast<std::uint32_t>(kind) - 4U < 0xfffffffeU;
    auto const previous_in_group = (previous_kind & 0xfeU) == 2;
    auto const next_in_group = (static_cast<std::uint32_t>(next_kind) & 0xfeU) == 2;
    if (!kind_flag) {
        settings->box_texture = true;
    }
    auto const previous_limit = own_extent < previous_extent ? own_extent : previous_extent;
    auto const next_limit = own_extent < next_extent ? own_extent : next_extent;
    auto const inset_extent = own_extent + -0.005f;
    auto const inset_offset = inner_offset + -0.0025f;
    auto const not_inset = !inset;
    auto const reduced_extent = not_inset ? own_extent : inset_extent;
    auto const reduced_offset = not_inset ? inner_offset : inset_offset;
    ScopedCreationMeshBuilder scoped_builder;
    auto* const builder = scoped_builder.builder;
    engine::IntrusivePointer<engine::RefObject> material;
    if (length > 0.001) {
        auto const segments = segment_count(SegmentRounding::nearest, length, segment_spacing);
        auto const increment = (even_segment_count ? 1 : 0) & segments;
        auto const count = static_cast<std::int32_t>(static_cast<std::uint32_t>(segments) + static_cast<std::uint32_t>(increment));
        if (count != 0) {
            BandMRingListScope list_scope;
            auto& list = list_scope.list;
            auto const chamfered_profile = settings->chamfered_profile;
            auto const rounded_profile = settings->rounded_profile;
            auto const box_texture = settings->box_texture;
            auto const unchamfered = !chamfered_profile;
            list.ring_mode = kind_flag ? 2 : 1;
            list.chamfered_profile = chamfered_profile;
            list.mirrored = settings->mirrored;
            list.inverted = settings->inverted;
            list.start_cap = settings->start_cap;
            list.end_cap = settings->end_cap;
            list.rounded_profile = unchamfered ? rounded_profile : 0;
            list.smooth_normals = unchamfered ? !box_texture : true;
            list.alternate_texture_layout = unchamfered && box_texture;
            list.linear_texture = settings->linear_texture;
            list.half_width = shape * 0.5f;
            list.texture_scale = static_cast<float>(0.5 / segment_spacing);
            list.sky_light_alpha = 0xff;
            list.previous_variant = -1;
            auto const options = track_sky_light_varies(count, track, track_length, length, start_position, end_position);
            auto const settings_copy = *settings;
            material = settings_copy.spine_material(first_source, second_source, track, context, SpineMaterialSource::main, options);
            if (count >= 0) {
                auto const first_ring_flag = kind_outside_group && previous_in_group;
                auto const not_last_special = !(kind_outside_group && next_in_group);
                auto const base_offset = outer_offset + reduced_offset;
                auto const last_first_value = sign_half * next_limit + base_offset;
                auto const count_float = static_cast<float>(count);
                auto const middle_offset = reduced_offset + third_offset;
                auto const first_first_value = sign_half * previous_limit + base_offset;
                auto const limit = static_cast<std::int32_t>(static_cast<std::uint32_t>(count) + 1U);
                std::int32_t index = 0;
                do {
                    auto const position = segment_boundary_position(index, count, track_length, length, start_position, end_position);
                    engine::Matrix4x3rm<float> frame;
                    track->single_precision_frame_at_distance(TrackTrace::center, position, !local_space, frame);
                    if (index == 0 && !ignores_skew && start_skew != 0.0) {
                        skew_around_y(frame, static_cast<float>(context->start_skew));
                    }
                    if (count == index && !ignores_skew && end_skew != 0.0) {
                        skew_around_y(frame, static_cast<float>(context->end_skew));
                    }
                    auto const* const custom_track = track->custom_track();
                    if (custom_track != nullptr) {
                        auto const coord = track->step_coord_from_distance(TrackTrace::center, position);
                        float sky_light_factor;
                        custom_track->four_dimensional_parameter_and_sky_light_factor_at(nullptr, &sky_light_factor, coord);
                        auto const clamped = std::fmin(sky_light_factor, 1.0f);
                        auto const scaled = clamped * 255.0f;
                        auto const selected = sky_light_factor > 0.0f ? scaled : 0.0f;
                        auto const rounding = selected < 0.0f ? -0.49999988f : 0.5f;
                        list.sky_light_alpha = static_cast<std::int32_t>(selected + rounding);
                    }
                    float vertical_center;
                    float vertical_extent;
                    if (index == 0 && first_ring_flag) {
                        vertical_center = first_first_value;
                        vertical_extent = previous_limit;
                    } else if (!(not_last_special || count != index)) {
                        vertical_center = last_first_value;
                        vertical_extent = next_limit;
                    } else {
                        auto const t = static_cast<float>(index) / count_float;
                        auto u = t + -0.5f;
                        u = u + u;
                        auto const rest_u = 1.0f - u;
                        auto interpolated_end = next_limit * u;
                        interpolated_end = reduced_extent * rest_u + interpolated_end;
                        auto const w = t + t;
                        auto const rest_w = 1.0f - w;
                        auto interpolated_start = reduced_extent * w;
                        interpolated_start = previous_limit * rest_w + interpolated_start;
                        auto const chosen = !(t <= 0.5f) ? interpolated_end : interpolated_start;
                        vertical_center = sign_half * chosen + middle_offset;
                        vertical_extent = chosen;
                    }
                    list.append_ring(&frame, 0.0f, vertical_center, vertical_extent);
                    ++index;
                } while (limit != index);
            }
            list.build_mesh(builder, material.get(), nullptr);
            engine::ShaderFlag const attach_flags{};
            auto* const attached_material = material.get();
            attach_mesh_with_materials(static_cast<engine::JobState*>(first_source), static_cast<PathTable*>(second_source),
                                       builder->mesh.get(), 1, &attached_material, &attach_flags, level,
                                       !local_space);
        }
    }
    if (builder->mesh != nullptr && with_secondary_mesh) {
        auto const secondary_mesh = builder->mesh->create_secondary_mesh(false);
        set_mesh_reference(secondary_mesh.get());
    }
}
}
