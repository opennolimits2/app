#include "nolimits/railroad_track_style.hpp"

#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "engine/scalar_math.hpp"
#include "engine/vector.hpp"
#include "nolimits/box_spine_settings.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/edit_object_matrix_stack.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/model_placement_parameters.hpp"
#include "nolimits/paths.hpp"
#include "nolimits/section.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_lod_set.hpp"
#include "nolimits/track_lod_set_scope.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_mesh_output.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_styles.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <string>

namespace nolimits {
namespace {
using Frame = engine::Matrix4x3rm<float>;

constexpr float MODEL_SCALE = 3.0f;
}

void RailroadTrackStyle::place_connector(TrackMeshContext* context, engine::FilePath const& model_path, ModelPlacementParameters const& parameters, Frame local,
                                           float ratio) const {
    for (auto& row : local.rows) {
        row[0] = row[0] * ratio;
        row[1] = row[1] * ratio;
        row[2] = row[2] * ratio;
    }
    auto* const builder = context->builder;
    builder->push_matrix();
    builder->multiply(local);
    place_model(context, &model_path, &parameters);
    builder->pop_matrix();
}

void RailroadTrackStyle::build_tie_step(TrackMeshContext const* tie_context) const {
    auto* const context = const_cast<TrackMeshContext*>(tie_context);
    auto const branch_one_connectors = !has_flag(context->flags, CrossTieFlag::omits_branch_one_connectors) && context->level == TrackMeshLevel::highest;
    auto const branch_zero_connectors = !has_flag(context->flags, CrossTieFlag::omits_branch_zero_connectors) && context->level == TrackMeshLevel::highest;
    if (context->at_piece_start) {
        if (!context->open_start) {
            context->spawn_track_scene_object(railroad_tie_object_description());
        }
        return;
    }
    if (context->at_piece_end) {
        return;
    }
    auto const width = static_cast<double>(static_cast<float>(core.track_width));
    auto const ratio = static_cast<float>(width / 1.435);
    auto const ratio_wide = static_cast<double>(ratio);
    auto const beam_half_length = static_cast<float>((ratio_wide * 2.5) * 0.5);
    auto const beam_width = static_cast<float>(ratio_wide * 0.28);
    auto const beam_height = static_cast<float>(ratio_wide * 0.16);
    auto const connector_y = ratio * -0.161f;
    auto const beam_centre_y = static_cast<float>(ratio_wide * -0.008 + static_cast<double>(connector_y));
    auto* const material = context->output->railroad_plank_material();
    auto const options = BoxBeamOption::noisy_texture | BoxBeamOption::start_cap | BoxBeamOption::end_cap | BoxBeamOption::alternative_texture_axis;
    auto const beam_lowering = static_cast<double>(beam_height) * -0.5;
    auto const beam_y = static_cast<float>(static_cast<double>(beam_centre_y) + beam_lowering);
    engine::Vector3<float> const beam_from = {.x = -beam_half_length, .y = beam_y, .z = 0.0f};
    engine::Vector3<float> const beam_to = {.x = beam_half_length, .y = beam_y, .z = 0.0f};
    context->add_context_box_beam(material, &options, &beam_from, &beam_to, beam_width, beam_height, 0.0f);
    ModelPlacementParameters parameters;
    auto const level = context->level;
    if (level == TrackMeshLevel::highest) {
        parameters.places_bolts = true;
        parameters.second_bolt_option = true;
        parameters.scale = MODEL_SCALE;
    } else {
        parameters.scale = MODEL_SCALE;
        if (level == TrackMeshLevel::medium) {
            return;
        }
    }
    auto material_path = nolimits2_resource_path();
    auto model_path = nolimits2_resource_path();
    {
        engine::FilePath const relative("scenicrailroad/tie_connector/connector.lwo");
        model_path.append_path(relative);
    }
    {
        engine::FilePath const relative("scenicrailroad/tie_connector/connector.nl2mat");
        material_path.append_path(relative);
    }
    auto found = find_material(context->render_style, context->job_state, material_path);
    if (found) {
        parameters.replacement_materials[std::string("mat")] = found;
    }
    auto const connector_x = static_cast<float>(width * 0.5 + static_cast<double>(ratio * 0.03724627f));
    if (branch_zero_connectors) {
        auto local = Frame::identity();
        local.translate_locally(connector_x, connector_y, 0.0f);
        place_connector(context, model_path, parameters, local, ratio);
    }
    if (branch_one_connectors) {
        auto rotated = Frame::identity();
        rotated.rotate_locally_around_y(engine::radians(180.0f));
        rotated.translate_locally(connector_x, connector_y, 0.0f);
        place_connector(context, model_path, parameters, rotated, ratio);
        auto plain = Frame::identity();
        plain.translate_locally(-connector_x, connector_y, 0.0f);
        place_connector(context, model_path, parameters, plain, ratio);
    }
    if (branch_zero_connectors) {
        auto rotated = Frame::identity();
        rotated.rotate_locally_around_y(engine::radians(180.0f));
        rotated.translate_locally(-connector_x, connector_y, 0.0f);
        place_connector(context, model_path, parameters, rotated, ratio);
    }
}

namespace {
constexpr double SHIFT_FACTOR = -0.2;

constexpr CrossTieFlag wide_cross_tie_flags = CrossTieFlag::level_one | CrossTieFlag::level_two | CrossTieFlag::level_zero_color_map | CrossTieFlag::level_one_texture | CrossTieFlag::single_step;

constexpr CrossTieFlag narrow_cross_tie_flags = CrossTieFlag::level_one | CrossTieFlag::level_two | CrossTieFlag::ties_at_ends | CrossTieFlag::level_zero_color_map | CrossTieFlag::level_one_texture;
}

engine::Vector2<float> const*RailroadTrackStyle::rail_position(std::uint32_t index, std::int32_t) const {
    if (index > 1) {
        return nullptr;
    }
    return &rail_points[index];
}

engine::Vector3<double> RailroadTrackStyle::center_offset(Segment const*, std::int32_t) const {
    return {.x = 0, .y = 0, .z = 0};
}

void RailroadTrackStyle::add_slot_edit_objects(EditObjectMatrixStack* stack, std::int32_t) const {
    engine::Vector2<float> const first = {.x = rail_points[0].x - 0.3f, .y = rail_points[0].y};
    engine::Vector2<float> const second = {.x = rail_points[1].x + 0.3f, .y = rail_points[1].y};
    stack->add_line(&first, &second);
}

std::int32_t RailroadTrackStyle::has_feature(std::int32_t kind, Segment const*) const {
    return kind == 1;
}

std::int32_t RailroadTrackStyle::plain_track_slot(Segment const*, std::int32_t requested) const {
    return requested;
}

void RailroadTrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                               TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                               double piece_end, double) const {
    auto const* const track = segment->track();
    TrackLodSetScope outer_set(track->is_movable_branch());
    auto const current_slot = context->current_slot;
    auto switch_mirrored = SwitchTrackSides::straight_and_left;
    auto is_merge = false;
    auto uses_switch_track = false;
    if (track->is_movable_branch()) {
        auto const* const special_track = track->special_track();
        if (special_track != nullptr) {
            auto const* const switch_track = special_track->as_switch_track();
            if (switch_track != nullptr) {
                switch_mirrored = switch_track->mirrored;
                is_merge = switch_track->special_track_type() == SpecialTrackType::switch_track_merge;
                uses_switch_track = true;
            }
        }
    }
    auto const rail_width = static_cast<double>(static_cast<float>(core.track_width));
    auto const bed_width = rail_width / 1.435;
    auto const bed_width_single = static_cast<double>(static_cast<float>(bed_width));
    RailRoadRailSettings rail_settings;
    rail_settings.rail_width = rail_width;
    rail_settings.bed_width = bed_width_single;
    rail_settings.secondary_mesh = true;
    rail_settings.non_solid_secondary_mesh = true;
    auto const branch = track->branch_index();
    auto const weight = bed_width_single * 0.8 * segment->tie_spacing_factor();
    auto cross_tie_flags = weight > piece_length && piece_length > 0.0 ? wide_cross_tie_flags : narrow_cross_tie_flags;
    TrackSegmentBuildContext copy(*context);
    copy.settings().tie_color = 0xff3d4669u;
    copy.settings().wear_type = WearType::heavy;
    auto const bed_drop = static_cast<float>(bed_width_single * -0x1.6e978d1a9fbe8p-3);
    auto const add_rails = [&](TrackLodSet& set, bool mirrored, double length, double start, double end, double first_extra, double second_extra) {
        auto* const object = static_cast<FinalRenderSegment*>(set.shared_object());
        object->add_rail_road_render_rails(job_state, table, track, context, &rail_settings, mirrored, length, start, end, first_extra,
                                           second_extra);
    };
    auto const add_bed_spines = [&](TrackLodSet& set, double base_height) {
        auto* const object = static_cast<FinalRenderSegment*>(set.shared_object());
        object->add_rail_road_bed_spines(job_state, table, track, context, piece_length, piece_start, piece_end, core.track_width,
                                         base_height);
    };
    auto const add_cross_ties = [&](TrackLodSet& set, CrossTieFlag* flags) {
        auto* const object = static_cast<FinalRenderSegment*>(set.shared_object());
        object->add_cross_ties(job_state, table, track,
                               const_cast<Segment*>(segment), &copy, flags, nullptr, piece_length, piece_start, piece_end, weight, 0.0);
    };
    if (uses_switch_track) {
        TrackLodSetScope branch_set(false);
        auto const original_state = track->special_track()->state;
        auto const state_shift = original_state == branch ? 0.0f : -0.002f;
        const_cast<NLSpecialTrack*>(track->special_track())->set_state(branch, true);
        if (current_slot == 0) {
            add_bed_spines(branch_set.set(), static_cast<double>(state_shift + bed_drop));
        }
        auto const radius = special_tracks.switch_two_sided_radius;
        auto const half_width = rail_width * 0.5;
        auto const bed_term = bed_width * 0x1.311f16p-4 * 0.5;
        auto const reach = bed_term + (half_width + radius);
        double first_edge;
        double second_edge;
        double third_edge;
        double fourth_edge;
        if (switch_mirrored == SwitchTrackSides::straight_and_left || switch_mirrored == SwitchTrackSides::straight_and_right) {
            auto const edge_gap = (radius - half_width) - bed_term;
            auto const ratio = edge_gap / reach;
            auto const angle = std::acos(ratio > 0.0 ? std::fmin(ratio, 1.0) : 0.0);
            auto const corner = rail_width * -0.07;
            auto const curved = angle * radius + corner;
            auto const tangent = std::tan(angle) * edge_gap + corner;
            auto const curved_shifted = rail_width * SHIFT_FACTOR + curved;
            auto const tangent_shifted = rail_width * SHIFT_FACTOR + tangent;
            if (switch_mirrored != SwitchTrackSides::straight_and_right) {
                first_edge = curved;
                second_edge = tangent_shifted;
                third_edge = tangent;
                fourth_edge = curved_shifted;
            } else {
                first_edge = tangent;
                second_edge = curved_shifted;
                third_edge = curved;
                fourth_edge = tangent_shifted;
            }
        } else {
            auto const ratio = radius / reach;
            auto const angle = std::acos(ratio > 0.0 ? std::fmin(ratio, 1.0) : 0.0);
            auto const corner = rail_width * -0.05;
            first_edge = angle * radius + corner;
            second_edge = rail_width * SHIFT_FACTOR + first_edge;
            third_edge = first_edge;
            fourth_edge = second_edge;
        }
        if (branch == 1) {
            add_rails(branch_set.set(), false, piece_length, piece_start, piece_end, 0.0, 0.0);
            auto const length = piece_length - third_edge;
            if (is_merge) {
                add_rails(branch_set.set(), true, length, piece_start, length + piece_start, 0.0, engine::radians(77.0));
                add_rails(outer_set.set(), true, second_edge, piece_end - second_edge, piece_end, engine::radians(77.0), engine::radians(77.0));
            } else {
                add_rails(branch_set.set(), true, length, piece_end - length, piece_end, -engine::radians(77.0), 0.0);
                add_rails(outer_set.set(), true, second_edge, piece_start, second_edge + piece_start, -engine::radians(77.0), -engine::radians(77.0));
            }
            cross_tie_flags |= CrossTieFlag::omits_branch_one_connectors;
        } else if (branch == 0) {
            add_rails(branch_set.set(), true, piece_length, piece_start, piece_end, 0.0, 0.0);
            auto const length = piece_length - first_edge;
            if (is_merge) {
                add_rails(branch_set.set(), false, length, piece_start, length + piece_start, 0.0, -engine::radians(77.0));
                add_rails(outer_set.set(), false, fourth_edge, piece_end - fourth_edge, piece_end, -engine::radians(77.0), -engine::radians(77.0));
            } else {
                add_rails(branch_set.set(), false, length, piece_end - length, piece_end, engine::radians(77.0), 0.0);
                add_rails(outer_set.set(), false, fourth_edge, piece_start, fourth_edge + piece_start, engine::radians(77.0), engine::radians(77.0));
            }
            cross_tie_flags |= CrossTieFlag::omits_branch_zero_connectors;
        }
        if (static_cast<std::uint32_t>(current_slot) <= 1) {
            auto flags = cross_tie_flags;
            add_cross_ties(branch_set.set(), &flags);
        }
        track->attach_lod_set(job_state, table, &branch_set.set());
        const_cast<NLSpecialTrack*>(track->special_track())->set_state(original_state, true);
    } else {
        if (current_slot == 0) {
            add_bed_spines(outer_set.set(), static_cast<double>(bed_drop));
        }
        add_rails(outer_set.set(), true, piece_length, piece_start, piece_end, 0.0, 0.0);
        add_rails(outer_set.set(), false, piece_length, piece_start, piece_end, 0.0, 0.0);
        if (static_cast<std::uint32_t>(current_slot) <= 1) {
            auto flags = cross_tie_flags;
            add_cross_ties(outer_set.set(), &flags);
        }
    }
    track->attach_lod_set(job_state, table, &outer_set.set());
}

namespace {
constexpr double RAILROAD_SWITCH_RADIUS_FACTOR = 40.0;
}

RailroadTrackStyle::RailroadTrackStyle() : TrackStyle(TrackStyleId::railroad, 0.914) {
    auto const track_width = core.track_width;
    auto const half_width = static_cast<float>(track_width * 0.5);
    rail_points[0] = {.x = -half_width, .y = 0.0f};
    rail_points[1] = {.x = half_width, .y = 0.0f};
    special_tracks.switch_one_sided_angle = engine::radians(15.0);
    special_tracks.switch_one_sided_radius = track_width * RAILROAD_SWITCH_RADIUS_FACTOR;
    special_tracks.switch_two_sided_angle = engine::radians(15.0);
    special_tracks.switch_two_sided_radius = track_width * RAILROAD_SWITCH_RADIUS_FACTOR;
    special_tracks.can_switch_track_shift_left_right = false;
    special_tracks.can_switch_track_shift_others = false;
    special_tracks.can_switch_track_rotate_left_right_horz = true;
    special_tracks.can_switch_track_rotate_left_right_vert = false;
    special_tracks.can_switch_track_rotate_others_vert = false;
    special_tracks.can_switch_track_rotate_others_horz = true;
    special_tracks.swing_angle = 0x1.09f01b08f6423p-6;
    special_tracks.fixed_swing_pivot = true;
    special_tracks.fixed_swing_angle = true;
    core.cross_tie_open_end_margin = 0.0;
    core.spine_open_end_margin = 0.0;
    core.reset_spine_types();
    core.set_spine_type(0, "Normal")->weight = 0.8f;
    core.set_spine_type(1, "No Ballast")->weight = 0.8f;
    core.set_spine_type(2, "No Cross Ties")->weight = 0.8f;
}
}
