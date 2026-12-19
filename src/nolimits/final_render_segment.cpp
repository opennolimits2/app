#include "nolimits/final_render_segment.hpp"

#include "engine/allege.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"
#include "engine/moving_mesh_object.hpp"
#include "engine/program_environment.hpp"
#include "engine/render_submission.hpp"
#include "engine/render_view.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/final_cross_ties.hpp"
#include "nolimits/final_rail_road_bed_spine.hpp"
#include "nolimits/final_rail_road_render_rail.hpp"
#include "nolimits/final_render.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_element.hpp"
#include "nolimits/final_i_beam_box_spine.hpp"
#include "nolimits/final_render_level_of_detail.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_distance.hpp"
#include "nolimits/track_lod_mesh.hpp"
#include "nolimits/track_lod_set.hpp"
#include "nolimits/track_profile_sweep.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/various_types.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <utility>

namespace nolimits {
namespace {
constexpr engine::GameObjectFlag no_construction_flags{};
constexpr std::uint32_t FINAL_RENDER_SEGMENT_LAYERS = 0x10000;
constexpr auto MINIMUM_LENGTH = 0x1p-22;
constexpr auto MINIMUM_BAND_M_SPINE_LENGTH = 0.001;
constexpr auto SECOND_LEVEL_SPACING_FACTOR = 1.75;
constexpr auto FOURTH_LEVEL_SPACING_FACTOR = 4.25;
constexpr auto NEGATIVE_ROUNDING_DOUBLE = -0x1.ffffffffffffcp-2;
constexpr CrossTieFlag level_selection_flags =
    CrossTieFlag::level_one | CrossTieFlag::level_two | CrossTieFlag::level_three | CrossTieFlag::color_map | CrossTieFlag::texture |
    CrossTieFlag::level_zero_color_map | CrossTieFlag::level_zero_texture | CrossTieFlag::level_one_color_map | CrossTieFlag::level_one_texture |
    CrossTieFlag::level_two_color_map | CrossTieFlag::level_two_texture | CrossTieFlag::level_three_color_map | CrossTieFlag::level_three_texture;

CrossTieFlag level_tie_material(CrossTieFlag flags, CrossTieFlag color_map, CrossTieFlag texture) {
    auto material = CrossTieFlag{};
    if (has_flag(flags, color_map)) {
        material |= CrossTieFlag::color_map;
    }
    if (has_flag(flags, texture)) {
        material |= CrossTieFlag::texture;
    }
    return material;
}

struct GroupTotals {
    std::uint32_t first_total = 0;
    std::uint32_t second_total = 0;
    std::uint32_t third_total = 0;
    std::uint32_t fourth_total = 0;
};

GroupTotals group_totals(std::int32_t point_count, double floor_length, std::uint32_t step) {
    auto const point_count_double = static_cast<double>(point_count);
    auto const first_points = static_cast<std::uint32_t>(std::max(static_cast<std::int32_t>(point_count_double / 4.5), 1));
    auto const first_groups = (first_points - 1) / step + 1;
    auto const first_total = step * first_groups;
    auto const second_points = static_cast<std::uint32_t>(std::max(static_cast<std::int32_t>(point_count_double / 3.0), 1));
    auto const second_above = second_points > first_total ? 1u : 0u;
    auto const second_surplus = second_points > first_total ? second_points - first_total - 1 : 0u;
    auto const second_quotient = second_surplus / step;
    auto const second_groups = first_groups + (second_quotient + second_above);
    auto const second_total = step * second_groups;
    auto const third_points = static_cast<std::uint32_t>(std::max(static_cast<std::int32_t>(point_count_double / 1.5), 1));
    auto const third_above = third_points > second_total ? 1u : 0u;
    auto const third_surplus = third_points > second_total ? third_points - second_total - 1 : 0u;
    auto const doubled_length = static_cast<std::int32_t>(std::ceil(floor_length + floor_length));
    auto const point_floor = std::max(point_count, doubled_length);
    auto const third_quotient = third_surplus / step;
    auto const third_groups = first_groups + (third_above + second_above + third_quotient + second_quotient);
    auto const third_total = step * third_groups;
    auto const below_floor = static_cast<std::int32_t>(third_total) < point_floor ? 1u : 0u;
    auto const floor_surplus = static_cast<std::uint32_t>(std::max(point_floor, static_cast<std::int32_t>(third_total))) - (third_total + below_floor);
    auto const fourth_groups = third_groups + (floor_surplus / step + below_floor);
    return {.first_total = first_total, .second_total = second_total, .third_total = third_total, .fourth_total = step * fourth_groups};
}
}

void FinalRenderSegment::place(std::size_t level, std::unique_ptr<NLFinalRenderElement> element) {
    auto const index = static_cast<std::uint32_t>(slot_count);
    if (index > 7 || slots[index][level] != nullptr) {
        return;
    }
    slots[index][level] = std::move(element);
}

void FinalRenderSegment::place_if_present(std::size_t level, std::unique_ptr<NLFinalRenderElement> element) {
    if (element == nullptr) {
        return;
    }
    place(level, std::move(element));
}

void FinalRenderSegment::count_slot() {
    if (slot_count <= 7) {
        ++slot_count;
    }
}

FinalRenderSegment::FinalRenderSegment(bool moving_object) : MovingMeshObject(&no_construction_flags, nullptr, nullptr) {
    if (requested_render_layers != FINAL_RENDER_SEGMENT_LAYERS) {
        requested_render_layers = FINAL_RENDER_SEGMENT_LAYERS;
        apply_render_layers();
    }
    flags = with_flag(flags, engine::GameObjectFlag::moving_object, moving_object);
}

void FinalRenderSegment::attach_lod_set(engine::JobState* job_state, PathTable* table, TrackLodSet* set) {
    ASSERT(static_cast<FinalRenderSegment*>(set->shared.get()) == this);
    set->merge_duplicate_slots();
    set->create_module_elements(job_state, table);
    if (slot_count < 1) {
        return;
    }
    engine::IntrusivePointer<engine::Model> model;
    for (std::int32_t index = 0; index < slot_count; ++index) {
        for (std::size_t level = 0; level != FINAL_RENDER_LEVEL_COUNT; ++level) {
            auto* const element = slots[index][level].get();
            if (element == nullptr) {
                continue;
            }
            auto* const mesh_reference = element->mesh_reference.get();
            if (mesh_reference == nullptr) {
                continue;
            }
            if (model.get() == nullptr) {
                model.reset(new engine::Model());
            }
            model->add_mesh(mesh_reference);
            element->clear_mesh_reference();
        }
    }
    if (model.get() == nullptr) {
        return;
    }
    model->update_material_list();
    model->merge_meshes();
    if (!model->has_meshes()) {
        return;
    }
    engine::IntrusivePointer<engine::MeshBase> mesh = model->mesh_reference(0);
    {
        engine::FilePath path;
        mesh->bounds(*job_state, path);
    }
    engine::OrientedBoundingBox box;
    mesh->compute_bounding_box(&box, nullptr);
    set_mesh(static_cast<engine::RefObject*>(mesh.get()));
    engine::IntrusivePointer<engine::Node> node = engine::create_node();
    node->set_name(mesh->name);
    {
        auto owner = engine::create_node_owner();
        owner->set_mesh(mesh.get());
        engine::NodeOwnerReference moved_owner(std::move(owner));
        node->set_owner(moved_owner);
    }
    set_node(node.get(), nullptr);
    flags = (flags & ~engine::bounds_state_flags) | engine::GameObjectFlag::renderable | engine::GameObjectFlag::world_changed;
    local_bounding_box = box;
    update_hierarchy(true, false, 0);
}

void FinalRenderSegment::add_beam_box_spines(void* first_source, void* second_source, Track const* track,
                                             TrackSegmentBuildContext const* context, BoxSpineSettings* settings, BeamSpineShape shape,
                                             double length, double start_position, double end_position, double piece_length, double width,
                                             double height, double wall_thickness, double lateral_offset, double vertical_offset) {
    if (has_flag(flags, engine::GameObjectFlag::moving_object)) {
        settings->local_space = true;
    }
    if (context->open_start) {
        auto const extent = context->track_style->core.spine_open_end_margin;
        auto const track_length = track->trace_length(TrackTrace::center);
        start_position = advance_track_position(track->is_closed_circuit(), false, track_length, start_position, extent);
        length -= extent;
    }
    if (context->open_end) {
        auto const extent = context->track_style->core.spine_open_end_margin;
        auto const track_length = track->trace_length(TrackTrace::center);
        end_position = advance_track_position(track->is_closed_circuit(), false, track_length, end_position, -extent);
        length -= extent;
    }
    if (length <= MINIMUM_LENGTH) {
        return;
    }
    auto const base_settings = *settings;
    auto first_settings = base_settings;
    first_settings.rounded_profile = true;
    first_settings.variant = 2;
    auto second_settings = base_settings;
    second_settings.with_secondary_mesh = true;
    second_settings.variant = 1;
    auto const third_settings = base_settings;
    auto const point_count = context->point_count;
    auto const piece_count = static_cast<std::int32_t>(std::ceil(length / piece_length));
    auto const point_count_double = static_cast<double>(point_count);
    std::int32_t first_count = std::max(point_count, piece_count);
    std::int32_t second_count = std::max(static_cast<std::int32_t>(point_count_double / 1.75), 1);
    std::int32_t third_count = std::max(static_cast<std::int32_t>(point_count_double / 4.25), 1);
    std::int32_t fourth_count = third_count;
    std::int32_t first_step = 0;
    std::int32_t second_step = 0;
    std::int32_t third_step = 0;
    std::int32_t fourth_step = 0;
    align_level_of_detail_counts(&first_count, &second_count, &third_count, &fourth_count, &first_step, &second_step, &third_step, &fourth_step,
                                 length, 2.0);
    auto const width_float = static_cast<float>(width);
    auto const height_float = static_cast<float>(height);
    auto const wall_thickness_float = static_cast<float>(wall_thickness);
    auto const lateral_offset_float = static_cast<float>(lateral_offset);
    auto const vertical_offset_float = static_cast<float>(vertical_offset);
    auto const create_spine = [&](std::int32_t count, std::int32_t step, BoxSpineSettings const* level_settings, std::int32_t level) {
        if (shape == BeamSpineShape::i_beam) {
            return FinalIBeamBoxSpine::create(first_source, second_source, track, count, step, context, level_settings, length, start_position,
                                              end_position, 2.0, width_float, height_float, wall_thickness_float, lateral_offset_float,
                                              vertical_offset_float, level);
        }
        return create_c_beam_box_spine(first_source, second_source, track, count, step, context, level_settings,
                                       shape == BeamSpineShape::mirrored_c_beam, length, start_position, end_position, 2.0, width_float, height_float,
                                       wall_thickness_float, lateral_offset_float, vertical_offset_float, level);
    };
    place_if_present(0, create_spine(first_count, first_step, &first_settings, 0));
    place_if_present(1, create_spine(second_count, second_step, &second_settings, 1));
    place_if_present(3, create_spine(fourth_count, fourth_step, &third_settings, 3));
    count_slot();
}

void FinalRenderSegment::add_hard_box_spines(void* first_source, void* second_source, Track const* track,
                                               TrackSegmentBuildContext const* context, HardBoxSpineSettings const* settings,
                                               RailSweepOutput* observer, double length, double start_position, double end_position,
                                               double piece_length, double width, double height, double lateral_offset,
                                               double vertical_offset) {
    auto const& box_settings = settings->settings;
    auto const local_space = !has_flag(flags, engine::GameObjectFlag::moving_object) ? box_settings.local_space : true;
    if (context->open_start && !box_settings.extends_to_open_start) {
        auto const extent = context->track_style->core.spine_open_end_margin;
        auto const track_length = track->trace_length(TrackTrace::center);
        start_position = advance_track_position(track->is_closed_circuit(), false, track_length, start_position, extent);
        length -= extent;
    }
    if (context->open_end && !box_settings.extends_to_open_end) {
        auto const extent = context->track_style->core.spine_open_end_margin;
        auto const track_length = track->trace_length(TrackTrace::center);
        end_position = advance_track_position(track->is_closed_circuit(), false, track_length, end_position, -extent);
        length -= extent;
    }
    if (length <= MINIMUM_LENGTH) {
        return;
    }
    auto const profile_length = settings->profile_length;
    auto const texture_length = settings->texture_length;
    std::int32_t first_count;
    std::int32_t second_count;
    std::int32_t third_count;
    std::int32_t fourth_count;
    std::int32_t first_step;
    std::int32_t second_step;
    std::int32_t third_step;
    std::int32_t fourth_step;
    if (box_settings.uniform_point_count) {
        first_count = context->point_count;
        second_count = context->point_count;
        third_count = context->point_count;
        fourth_count = context->point_count;
        first_step = 1;
        second_step = 1;
        third_step = 1;
        fourth_step = 1;
    } else {
        auto const point_count = context->point_count;
        auto const piece_count = static_cast<std::int32_t>(std::ceil(length / piece_length));
        auto const point_count_double = static_cast<double>(point_count);
        first_count = std::max(point_count, piece_count);
        second_count = std::max(static_cast<std::int32_t>(point_count_double / SECOND_LEVEL_SPACING_FACTOR), 1);
        third_count = std::max(static_cast<std::int32_t>(point_count_double / FOURTH_LEVEL_SPACING_FACTOR), 1);
        fourth_count = third_count;
        first_step = 0;
        second_step = 0;
        third_step = 0;
        fourth_step = 0;
        align_level_of_detail_counts(&first_count, &second_count, &third_count, &fourth_count, &first_step, &second_step, &third_step, &fourth_step,
                                     length, profile_length);
    }
    auto first_settings = *settings;
    first_settings.settings.local_space = local_space;
    first_settings.settings.variant = 2;
    auto const width_float = static_cast<float>(width);
    auto const height_float = static_cast<float>(height);
    auto const lateral_offset_float = static_cast<float>(lateral_offset);
    auto const vertical_offset_float = static_cast<float>(vertical_offset);
    place_if_present(0,
                     create_hard_box_spine(first_source, second_source, track, first_count, first_step, context, &first_settings, 0, length,
                                           start_position, end_position, texture_length, profile_length, width_float, height_float,
                                           lateral_offset_float, vertical_offset_float, observer));
    if (!box_settings.single_spine) {
        auto second_settings = *settings;
        second_settings.settings.local_space = local_space;
        second_settings.settings.with_secondary_mesh = true;
        second_settings.settings.variant = 1;
        place_if_present(1,
                         create_hard_box_spine(first_source, second_source, track, second_count, second_step, context, &second_settings, 1,
                                               length, start_position, end_position, texture_length, profile_length, width_float, height_float,
                                               lateral_offset_float, vertical_offset_float, observer));
        auto third_settings = *settings;
        third_settings.settings.local_space = local_space;
        place_if_present(3,
                         create_hard_box_spine(first_source, second_source, track, fourth_count, fourth_step, context, &third_settings, 3,
                                               length, start_position, end_position, texture_length, profile_length, width_float, height_float,
                                               lateral_offset_float, vertical_offset_float, observer));
    }
    count_slot();
}

void FinalRenderSegment::add_rail_road_bed_spines(void* first_source, void* second_source, Track const* track,
                                                    TrackSegmentBuildContext const* context, double length, double start_position,
                                                    double end_position, double scale, double base_height) {
    if (length <= MINIMUM_LENGTH) {
        return;
    }
    TubeFlag edge_flags{};
    if (context->open_start || context->previous_slot != context->current_slot) {
        edge_flags = TubeFlag::start_cap;
    }
    if (context->open_end || context->current_slot != context->next_slot) {
        edge_flags |= TubeFlag::end_cap;
    }
    auto const point_count = context->point_count;
    auto const ring_ratio = length / 2.2;
    auto const ring_offset = !(ring_ratio >= 0.0) ? NEGATIVE_ROUNDING_DOUBLE : 0.5;
    auto const step = static_cast<std::uint32_t>(std::max(static_cast<std::int32_t>(ring_ratio + ring_offset), 1));
    auto const totals = group_totals(point_count, length, step);
    auto const first_offset = context->end_extents.first_slope + context->end_extents.first_shift;
    auto const second_offset = context->end_extents.second_slope + context->end_extents.second_shift;
    auto const bed_width = scale * 2.5;
    auto const build_level = [&](std::size_t level, std::uint32_t total, TubeFlag level_flags) {
        auto element = std::make_unique<FinalRailRoadBedSpine>();
        auto build_flags = level_flags;
        element->build(first_source, second_source, track, context, static_cast<std::int32_t>(level), has_flag(flags, engine::GameObjectFlag::moving_object), &build_flags, length,
                       start_position, end_position, 0.2, bed_width, scale, base_height, first_offset, static_cast<std::int32_t>(total),
                       static_cast<std::int32_t>(total / step), second_offset);
        place(level, std::move(element));
    };
    build_level(0, totals.fourth_total, edge_flags | TubeFlag::secondary_mesh);
    if (totals.third_total != totals.fourth_total) {
        build_level(1, totals.third_total, edge_flags);
        if (totals.second_total != totals.third_total) {
            build_level(2, totals.second_total, edge_flags);
            if (totals.first_total != totals.second_total) {
                build_level(3, totals.first_total, edge_flags);
            }
        }
    }
    count_slot();
}

void FinalRenderSegment::add_rail_road_render_rails(void* first_source, void* second_source, Track const* track,
                                                      TrackSegmentBuildContext const* context, RailRoadRailSettings const* settings,
                                                      bool mirrored, double length, double start_position, double end_position,
                                                      double first_extra_offset, double second_extra_offset) {
    auto const edge_margin = settings->bed_width * 0x1.311f16p-4;
    auto const base_width = settings->rail_width + edge_margin;
    auto const half_width = base_width * 0.5;
    auto const negative_half_width = -(base_width * 0.5);
    auto const sweep_width = mirrored ? negative_half_width : half_width;
    auto const sweep = track->profile_sweep(context, start_position, end_position, length, sweep_width);
    auto const sweep_length = sweep.length;
    if (sweep_length < MINIMUM_LENGTH) {
        return;
    }
    auto const span_piece = settings->bed_width * 0.161f;
    auto const point_count = context->point_count;
    auto const margin_sum = edge_margin + edge_margin;
    auto const span = span_piece * 2.0 + margin_sum;
    auto const ring_ratio = sweep_length / span;
    auto const ring_offset = !(ring_ratio >= 0.0) ? NEGATIVE_ROUNDING_DOUBLE : 0.5;
    auto const step = static_cast<std::uint32_t>(std::max(static_cast<std::int32_t>(ring_ratio + ring_offset), 1));
    auto const totals = group_totals(point_count, sweep_length, step);
    auto const first_offset = sweep.first_offset + first_extra_offset;
    auto const second_offset = sweep.second_offset + second_extra_offset;
    auto const edge_flags = context->open_start ? TubeFlag::start_cap : TubeFlag{};
    auto const surface_flags = !context->open_end ?edge_flags : (edge_flags | TubeFlag::end_cap);
    auto const mirror_flags = mirrored ? TubeFlag{} : TubeFlag::mirrors_profile;
    auto outer_flags = TubeFlag::textured_with_height_map;
    auto inner_flags = TubeFlag::textured_with_height_map;
    if (settings->secondary_mesh) {
        auto detail_flags = TubeFlag::secondary_mesh | TubeFlag::textured_with_height_map;
        if (settings->non_solid_secondary_mesh) {
            detail_flags |= TubeFlag::non_solid_secondary_mesh;
        }
        if (totals.third_total == totals.fourth_total) {
            outer_flags = detail_flags;
        } else {
            inner_flags = detail_flags;
        }
    }
    auto const build_level = [&](std::size_t level, std::uint32_t total, TubeFlag level_flags) {
        auto element = std::make_unique<FinalRailRoadRenderRail>();
        auto const combined_flags = surface_flags | mirror_flags;
        auto build_flags = level_flags | combined_flags;
        auto const moving_object = has_flag(flags, engine::GameObjectFlag::moving_object);
        element->build(first_source, second_source, track, moving_object, static_cast<std::int32_t>(total), static_cast<std::int32_t>(total / step),
                       context->settings().wear_type, sweep_length, sweep.start_position, sweep.end_position, first_offset, second_offset,
                       negative_half_width, settings->bed_width, &build_flags, static_cast<std::int32_t>(level), !moving_object);
        place(level, std::move(element));
    };
    build_level(0, totals.fourth_total, outer_flags);
    if (totals.third_total != totals.fourth_total) {
        build_level(1, totals.third_total, inner_flags);
        if (totals.second_total != totals.third_total) {
            build_level(2, totals.second_total, TubeFlag::textured_with_height_map);
            if (totals.first_total != totals.second_total) {
                build_level(3, totals.first_total, TubeFlag::textured_with_height_map);
            }
        }
    }
    count_slot();
}

void FinalRenderSegment::add_band_m_box_spines(void* first_source, void* second_source, Track const* track,
                                                 TrackSegmentBuildContext const* context, BoxSpineSettings* settings,
                                                 std::uint32_t previous_kind, std::int32_t kind, double length, double start_position,
                                                 double end_position, double segment_spacing, std::uint8_t next_kind) {
    auto const extends_to_open_start = settings->extends_to_open_start;
    if (has_flag(flags, engine::GameObjectFlag::moving_object)) {
        settings->local_space = true;
    }
    auto const extends_to_open_end = settings->extends_to_open_end;
    if (!extends_to_open_start) {
        auto extent = context->end_extents.first_lateral;
        if (context->open_start) {
            extent += context->track_style->core.spine_open_end_margin;
        }
        if (extent > 0.0) {
            auto const track_length = track->trace_length(TrackTrace::center);
            start_position = advance_track_position(track->is_closed_circuit(), false, track_length, start_position, extent);
            length -= extent;
        }
    }
    if (!extends_to_open_end) {
        auto extent = context->end_extents.second_lateral;
        if (context->open_end) {
            extent += context->track_style->core.spine_open_end_margin;
        }
        if (extent > 0.0) {
            auto const track_length = track->trace_length(TrackTrace::center);
            end_position = advance_track_position(track->is_closed_circuit(), false, track_length, end_position, -extent);
            length -= extent;
        }
    }
    if (length <= MINIMUM_BAND_M_SPINE_LENGTH) {
        return;
    }
    auto const base_settings = *settings;
    auto const create = [&](BoxSpineSettings const& variant, std::int32_t level) {
        return create_band_m_box_spine(first_source, second_source, track, context, &variant, previous_kind, kind, next_kind, length,
                                       start_position, end_position, segment_spacing, level);
    };
    auto first_settings = base_settings;
    first_settings.variant = 2;
    auto second_settings = base_settings;
    second_settings.with_secondary_mesh = true;
    second_settings.variant = 1;
    if (static_cast<std::uint32_t>(kind) <= 7 && ((1u << kind) & 0xc8u) != 0) {
        place_if_present(0, create(first_settings, 0));
        place_if_present(1, create(second_settings, 1));
        if (context->settings().spine_color_scheme == 0) {
            place_if_present(3, create(base_settings, 3));
        }
        count_slot();
        return;
    }
    auto const level_three_variant = context->settings().spine_color_scheme == 0 ?base_settings.variant : static_cast<std::uint8_t>(1);
    first_settings.rounded_profile = true;
    place_if_present(0, create(first_settings, 0));
    place_if_present(1, create(second_settings, 1));
    auto third_settings = base_settings;
    third_settings.variant = level_three_variant;
    place_if_present(3, create(third_settings, 3));
    count_slot();
}

void FinalRenderSegment::add_box_spines(void* first_source, void* second_source, Track const* track, std::int32_t rings_per_repeat,
                                          TrackSegmentBuildContext const* context, BoxSpineSettings* settings, double length,
                                          double start_position, double end_position, double segment_spacing, double width, double first_extent,
                                          double second_extent, double third_extent) {
    if (has_flag(flags, engine::GameObjectFlag::moving_object)) {
        settings->local_space = true;
    }
    if (context->open_start) {
        auto const track_length = track->trace_length(TrackTrace::center);
        auto const extent = context->track_style->core.spine_open_end_margin;
        start_position = advance_track_position(track->is_closed_circuit(), false, track_length, start_position, extent);
        length -= context->track_style->core.spine_open_end_margin;
    }
    if (context->open_end) {
        auto const track_length = track->trace_length(TrackTrace::center);
        auto const extent = context->track_style->core.spine_open_end_margin;
        end_position = advance_track_position(track->is_closed_circuit(), false, track_length, end_position, -extent);
        length -= context->track_style->core.spine_open_end_margin;
    }
    if (length <= MINIMUM_LENGTH) {
        return;
    }
    auto const base_settings = *settings;
    auto const create = [&](BoxSpineSettings const& variant, std::int32_t level, double spacing) {
        return create_box_spine(first_source, second_source, track, rings_per_repeat, context, &variant, level, length, start_position, end_position,
                                spacing, width, first_extent, second_extent, third_extent);
    };
    auto first_settings = base_settings;
    first_settings.rounded_profile = true;
    first_settings.variant = 2;
    place_if_present(0, create(first_settings, 0, segment_spacing));
    auto second_settings = base_settings;
    second_settings.with_secondary_mesh = true;
    second_settings.variant = 1;
    place_if_present(1, create(second_settings, 1, segment_spacing * SECOND_LEVEL_SPACING_FACTOR));
    place_if_present(3, create(base_settings, 3, segment_spacing * FOURTH_LEVEL_SPACING_FACTOR));
    count_slot();
}

void FinalRenderSegment::add_cross_ties(engine::JobState* job_state, PathTable* render_style, Track const* track,
                                          void* unused_argument, TrackSegmentBuildContext const* context, CrossTieFlag* flags_pointer,
                                          engine::BaseObject* options, double range_length, double range_begin, double range_end,
                                          double segment_length, double margin) {
    auto const first_lateral = context->end_extents.first_lateral;
    auto const second_lateral = context->end_extents.second_lateral;
    auto const start_offset = first_lateral != 0.0 ? first_lateral : -0.0;
    auto const start_trim = first_lateral != 0.0 ? first_lateral : 0.0;
    auto const trimmed_length = range_length - start_trim;
    auto const end_trim = second_lateral == 0.0 ? 0.0 : second_lateral;
    auto const usable_length = trimmed_length - end_trim;
    if (usable_length < MINIMUM_LENGTH) {
        return;
    }
    auto const* const coaster = track->coaster();
    if (coaster == nullptr) {
        return;
    }
    auto* const coaster_style = coaster->style.get();
    if (coaster_style == nullptr) {
        return;
    }
    auto* const track_style = coaster_style->track_style.get();
    if (track_style == nullptr) {
        return;
    }
    auto const begin = start_offset + range_begin;
    auto const end = range_end - end_trim;
    auto const flag_bits = *flags_pointer;
    auto base_flags = flag_bits & ~level_selection_flags;
    if (has_flag(flags, engine::GameObjectFlag::moving_object)) {
        base_flags |= CrossTieFlag::local_space;
    }
    auto const applies_instancing = !has_flag(flags, engine::GameObjectFlag::moving_object);
    auto const create_level = [&](std::int32_t level, CrossTieFlag level_flags, bool apply_instancing_flags) {
        auto const index = static_cast<std::uint32_t>(slot_count);
        auto element = std::make_unique<FinalCrossTies>(job_state, render_style, track, unused_argument, context, level, &level_flags,
                                                          usable_length, begin, end, segment_length, margin, options, apply_instancing_flags,
                                                          context->attachments, track_style);
        if (index > 7 || slots[index][level] != nullptr) {
            return;
        }
        slots[index][level] = std::move(element);
    };
    create_level(0, level_tie_material(flag_bits, CrossTieFlag::level_zero_color_map, CrossTieFlag::level_zero_texture) | base_flags,
                 applies_instancing);
    if (has_flag(*flags_pointer, CrossTieFlag::level_one)) {
        create_level(1, level_tie_material(*flags_pointer, CrossTieFlag::level_one_color_map, CrossTieFlag::level_one_texture) | base_flags,
                     !has_flag(flags, engine::GameObjectFlag::moving_object));
    }
    if (has_flag(*flags_pointer, CrossTieFlag::level_two)) {
        create_level(2, level_tie_material(*flags_pointer, CrossTieFlag::level_two_color_map, CrossTieFlag::level_two_texture) | base_flags,
                     !has_flag(flags, engine::GameObjectFlag::moving_object));
    }
    if (has_flag(*flags_pointer, CrossTieFlag::level_three)) {
        create_level(3, level_tie_material(*flags_pointer, CrossTieFlag::level_three_color_map, CrossTieFlag::level_three_texture) | base_flags,
                     !has_flag(flags, engine::GameObjectFlag::moving_object));
    }
    count_slot();
}

FinalRenderSegment::~FinalRenderSegment() {
    for (std::int64_t index = 0; index < slot_count; ++index) {
        for (auto& element : slots[static_cast<std::size_t>(index)]) {
            element.reset();
        }
    }
}

std::int32_t FinalRenderSegment::select_level_of_detail(engine::ViewState const&) const {
    return 0;
}

void FinalRenderSegment::render(engine::ViewState const* view, std::int32_t) {
    auto const moveable = has_flag(flags, engine::GameObjectFlag::moving_object);
    if (moveable) {
        auto& states = engine::current_render_objects;
        states[0] = this;
        states[1] = this;
    } else {
        engine::set_current_render_object(this);
    }
    auto const squared_distance = bounding_box.squared_distance_to(view->level_of_detail_position);
    auto const distance = view->level_of_detail_distance_scale * squared_distance + view->level_of_detail_distance_bias;
    std::uint32_t level = 0;
    if (distance > 3364.0f) {
        level = 3;
    } else if (distance > 1444.0f) {
        level = 2;
    } else {
        level = distance > 81.0f ? 1 : 0;
    }
    for (std::int64_t row = 0; row < slot_count; ++row) {
        auto const& levels = slots.data()[row];
        auto* element = levels.data()[level].get();
        if (element == nullptr) {
            if (level == 0) {
                continue;
            }
            element = levels.data()[level - 1].get();
            if (element == nullptr) {
                if (level < 2) {
                    continue;
                }
                element = levels.data()[level - 2].get();
                if (element == nullptr) {
                    if (level != 3) {
                        continue;
                    }
                    element = levels.data()[level - 3].get();
                    if (element == nullptr) {
                        continue;
                    }
                }
            }
        }
        element->submit_render_list(*view);
    }
    if (moveable) {
        engine::finish_object_render();
        return;
    }
    engine::current_render_objects[1] = nullptr;
}
}
