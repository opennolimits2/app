#include "nolimits/vekoma_mk1100_v2_track_style.hpp"

#include "engine/file_path.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/bolt_flange_parameters.hpp"
#include "nolimits/box_spine_settings.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/curvature.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/model_placement_parameters.hpp"
#include "nolimits/option_names.hpp"
#include "nolimits/rail_profile_sweep.hpp"
#include "nolimits/section.hpp"
#include "nolimits/section_devices.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_distance.hpp"
#include "nolimits/track_lod_mesh.hpp"
#include "nolimits/track_lod_set.hpp"
#include "nolimits/track_lod_set_scope.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_mesh_output.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_style_slot_helpers.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
namespace {
constexpr std::int32_t MK1100_V2_STATION_SLOT_LIMIT = 2;

constexpr std::array<std::uint8_t, 3> SLOT_ZERO_RAIL_PAIRS = {0, 2, 1};

constexpr std::array<std::uint8_t, 3> SLOT_ONE_RAIL_PAIRS = {0, 3, 1};

constexpr std::array<std::uint8_t, 4> SLOT_TWO_RAIL_PAIRS = {4, 0, 1, 5};

constexpr std::array<std::uint8_t, 2> SLOT_THREE_RAIL_PAIRS = {0, 1};
}

engine::Vector2<float> const*VekomaMK1100V2TrackStyle::rail_position(std::uint32_t index, std::int32_t slot) const {
    auto const rail_pair_point = [this, index](auto const& pairs) -> engine::Vector2<float> const* {
        if (index >= pairs.size()) {
            return nullptr;
        }
        return &rail_points[pairs[index]];
    };
    switch (static_cast<std::uint32_t>(slot)) {
    case 0:
        return rail_pair_point(SLOT_ZERO_RAIL_PAIRS);
    case 1:
        return rail_pair_point(SLOT_ONE_RAIL_PAIRS);
    case 2:
        return rail_pair_point(SLOT_TWO_RAIL_PAIRS);
    case 3:
        return rail_pair_point(SLOT_THREE_RAIL_PAIRS);
    default:
        return nullptr;
    }
}

engine::Vector3<double> VekomaMK1100V2TrackStyle::center_offset(Segment const* segment, std::int32_t) const {
    auto const offset = mapped_slot(segment) == 1 ? -0.56 : -0.47;
    return {.x = 0, .y = offset, .z = 0};
}

std::int32_t VekomaMK1100V2TrackStyle::plain_track_slot(Segment const* segment, std::int32_t requested) const {
    auto const* const section = segment->section;
    auto const* const track = segment->track();
    auto const* const special_track = track->special_track();
    if (special_track != nullptr) {
        if (special_track->as_switch_track() == nullptr) {
            return 2;
        }
        if (track->is_movable_branch()) {
            return 2;
        }
        auto const* const switch_track = special_track->as_switch_track();
        if (switch_track != nullptr && switch_track->motion == SwitchMotion::shift) {
            return 2;
        }
        return 3;
    }
    auto const& settings = section->settings;
    auto const transport_visible = settings.transport_type != TransportType::hidden;
    auto const transport_blocks = settings.transport_enabled && transport_visible;
    switch (settings.type) {
    case SectionType::track:
        return clamped_slot(requested, MK1100_V2_STATION_SLOT_LIMIT);
    case SectionType::station:
    case SectionType::brake:
        if (settings.brake_type != BrakeType::hidden || transport_blocks) {
            return 2;
        }
        return clamped_slot(requested, MK1100_V2_STATION_SLOT_LIMIT);
    case SectionType::lift:
        return 2;
    case SectionType::transport:
        if (transport_visible) {
            return 2;
        }
        return clamped_slot(requested, MK1100_V2_STATION_SLOT_LIMIT);
    case SectionType::storage:
        if (transport_blocks) {
            return 2;
        }
        return clamped_slot(requested, MK1100_V2_STATION_SLOT_LIMIT);
    }
    return 2;
}

void VekomaMK1100V2TrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    if (alternative) {
        apply_brake_consts(info, "vek_mk1103", FIRST_BRAKE_TYPE_NAME);
        return;
    }
    apply_brake_consts(info, "vek_mk1100_v2", FIRST_BRAKE_TYPE_NAME);
}

void VekomaMK1100V2TrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const* request) const {
    if (alternative) {
        apply_brake_consts(info, "vek_mk1103", "brakeb1");
        return;
    }
    if (request->options->has_launch_version()) {
        apply_brake_consts(info, "vek_mk1100_v2", "brakeb1");
        return;
    }
    apply_brake_consts(info, "vek_mk1100_v2", "brakeb2");
}

void VekomaMK1100V2TrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const* request) const {
    if (alternative) {
        apply_transport_consts(info, "vek_mk1103", "transporta1");
        return;
    }
    if (request->options->has_launch_version()) {
        apply_transport_consts(info, "vek_mk1100_v2", "transporta1");
        return;
    }
    apply_transport_consts(info, "vek_mk1100_v2", "transporta2");
}

void VekomaMK1100V2TrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const* request) const {
    if (alternative) {
        apply_transport_consts(info, "vek_mk1103", "transportb1");
        return;
    }
    if (request->options->has_launch_version()) {
        apply_transport_consts(info, "vek_mk1100_v2", "transportb1");
        return;
    }
    apply_transport_consts(info, "vek_mk1100_v2", "transportb2");
}

namespace {
constexpr float RAIL_OFFSET_SCALE = 0.5f;

constexpr double PROTECTION_INSET = 0.2;

constexpr double SPINE_WIDTH = 0.074f;

constexpr double SPINE_HEIGHT = 0.02f;

constexpr double SPINE_LATERAL_OFFSET = 0.1f;

constexpr double SPINE_VERTICAL_OFFSET = 0.245f;

constexpr double PROTECTION_WIDTH = 0x1.26e97ap-4;

constexpr double PROTECTION_HEIGHT = 0.01f;

constexpr double PROTECTION_VERTICAL_OFFSET = 0.26f;

constexpr double BEAM_EDGE_TRIM = 0.01;

constexpr double BEAM_WIDTH = 0.12;

constexpr double BEAM_HEIGHT = 0.38;

constexpr double BEAM_WALL_THICKNESS = 0.02;

constexpr double BEAM_LATERAL_OFFSET = 0.45;

constexpr double BEAM_VERTICAL_OFFSET = -0.58f;

constexpr CrossTieFlag cross_tie_flags_value = CrossTieFlag::level_two | CrossTieFlag::level_three | CrossTieFlag::ignores_end_attachments | CrossTieFlag::level_zero_color_map;

constexpr std::int32_t PLAIN_SLOT = 2;
}

void VekomaMK1100V2TrackStyle::build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment,
                                                      TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                                      double piece_end, double) const {
    auto const* const track = segment->track();
    TrackLodSetScope lod_set(track->is_movable_branch());
    auto const current_slot = context->current_slot;
    auto const rail_clearance = current_slot == 1 ? 0.29f : 0.2f;
    auto const rail_height = current_slot == 1 ? -0.39f : -0.3f;
    auto const add_rail = [&](TubeFlag flags_value, double side) {
        auto flags = flags_value;
        lod_set.set().add_tube_lods(job_state, table, track, context, &flags, piece_length, piece_start, piece_end, 0.07f,
                                    static_cast<float>(core.track_width * side), 0.0f, 0.0, 0.0);
    };
    add_rail(TubeFlag::rail, -RAIL_OFFSET_SCALE);
    add_rail(TubeFlag::mirrored_rail, RAIL_OFFSET_SCALE);
    auto swing = false;
    if (auto const* const special_track = track->special_track()) {
        if (auto const* const switch_track = special_track->as_switch_track()) {
            if (switch_track->mirrored == SwitchTrackSides::straight_and_left || switch_track->mirrored == SwitchTrackSides::straight_and_right) {
                swing = switch_track->motion == SwitchMotion::swing;
            }
        }
    }
    CustomCrossTieParams cross_tie_params;
    cross_tie_params.places_first_tire_protection = false;
    cross_tie_params.places_second_tire_protection = false;
    cross_tie_params.has_brake_ties = false;
    if (!alternative && !context->options->has_launch_version() &&
        context->section_devices.has_friction_device()) {
        auto const previous_active = context->previous_section_devices.has_friction_device();
        auto const next_active = context->next_section_devices.has_friction_device();
        auto& length = piece_length;
        auto range_start = piece_start;
        auto range_end = piece_end;
        double minimum;
        if (previous_active) {
            minimum = 0.001f;
        } else {
            auto const track_length = track->trace_length(TrackTrace::center);
            range_start = advance_track_position(track->is_closed_circuit(), false, track_length, piece_start, PROTECTION_INSET);
            length = length + -PROTECTION_INSET;
            minimum = 0x1.4d4fdf3bccccdp-1;
        }
        if (next_active) {
            range_end = piece_end;
        } else {
            auto const track_length = track->trace_length(TrackTrace::center);
            range_end = advance_track_position(track->is_closed_circuit(), false, track_length, piece_end, -PROTECTION_INSET);
            length = length + -PROTECTION_INSET;
            minimum = minimum + 0.65;
        }
        if (length >= minimum) {
            auto const segments = segment_count(SegmentRounding::nearest, length, 0.65);
            if (segments >= 1) {
                auto const piece = length / static_cast<double>(segments);
                RailSweepOutput sweep = {.observer = [offset = 0.17500001f, previous_active, next_active](engine::Matrix4x3rm<float>& frame, bool at_start,
                                                                                                              bool at_end) {
                    if ((at_start && !previous_active) || (at_end && !next_active)) {
                        frame.translate_locally(0.0f, -offset, 0.0f);
                    }
                }};
                TrackSegmentBuildContext copy(*context);
                copy.point_count = segments;
                HardBoxSpineSettings spine_settings;
                spine_settings.settings.start_cap = !previous_active;
                spine_settings.settings.end_cap = !next_active;
                spine_settings.settings.extends_to_open_start = true;
                spine_settings.settings.extends_to_open_end = true;
                spine_settings.settings.second_material = false;
                spine_settings.settings.single_spine = true;
                spine_settings.settings.uniform_point_count = true;
                spine_settings.settings.smooth_texture = false;
                spine_settings.settings.kind = 1;
                spine_settings.profile_length = 2.0;
                spine_settings.texture_length = 2.0;
                auto* const sweep_output = &sweep;
                auto const add_spines = [&](HardBoxSpineSettings const& spines, double width, double height, double lateral, double vertical) {
                    static_cast<FinalRenderSegment*>(lod_set.set().shared_object())
                        ->add_hard_box_spines(job_state, table, track, &copy, &spines, sweep_output, length, range_start, range_end, piece, width,
                                              height, lateral, vertical);
                };
                add_spines(spine_settings, SPINE_WIDTH, SPINE_HEIGHT, SPINE_LATERAL_OFFSET, SPINE_VERTICAL_OFFSET);
                add_spines(spine_settings, SPINE_WIDTH, SPINE_HEIGHT, -SPINE_LATERAL_OFFSET, SPINE_VERTICAL_OFFSET);
                engine::FilePath const material_path("base:data/coaster/protection_box/protection_box.nl2mat");
                auto found_material = find_material(table, job_state, material_path);
                HardBoxSpineSettings protection_settings;
                protection_settings.settings.start_cap = !previous_active;
                protection_settings.settings.end_cap = !next_active;
                protection_settings.settings.extends_to_open_start = true;
                protection_settings.settings.extends_to_open_end = true;
                protection_settings.settings.second_material = false;
                protection_settings.settings.single_spine = true;
                protection_settings.settings.uniform_point_count = true;
                protection_settings.settings.smooth_texture = true;
                protection_settings.settings.kind = 1;
                protection_settings.profile_length = 2.0;
                protection_settings.texture_length = 2.0;
                if (found_material.get() != nullptr) {
                    protection_settings.material = found_material;
                }
                protection_settings.profile_length = piece;
                protection_settings.texture_length = 0.164f;
                add_spines(protection_settings, PROTECTION_WIDTH, PROTECTION_HEIGHT, SPINE_LATERAL_OFFSET, PROTECTION_VERTICAL_OFFSET);
                add_spines(protection_settings, PROTECTION_WIDTH, PROTECTION_HEIGHT, -SPINE_LATERAL_OFFSET, PROTECTION_VERTICAL_OFFSET);
                cross_tie_params.has_brake_ties = true;
                if (!previous_active) {
                    auto const track_length = track->trace_length(TrackTrace::center);
                    auto const distance =
                        advance_track_position(track->is_closed_circuit(), false, track_length, range_start, PROTECTION_INSET);
                    track->single_precision_frame_at_distance(TrackTrace::center, distance, false, cross_tie_params.first_frame);
                    cross_tie_params.places_first_tire_protection = true;
                }
                if (!next_active) {
                    auto const track_length = track->trace_length(TrackTrace::center);
                    auto const distance = advance_track_position(track->is_closed_circuit(), false, track_length, range_end, -PROTECTION_INSET);
                    track->single_precision_frame_at_distance(TrackTrace::center, distance, false, cross_tie_params.second_frame);
                    cross_tie_params.places_second_tire_protection = true;
                }
            }
        }
    }
    if (!swing) {
        if (current_slot == PLAIN_SLOT) {
            auto const previous_cap = context->previous_slot != PLAIN_SLOT;
            auto const next_cap = context->next_slot != PLAIN_SLOT;
            BoxSpineSettings first_settings{.start_cap = previous_cap, .end_cap = next_cap};
            lod_set.set().add_beam_box_spine_lods(job_state, table, track, context, &first_settings, BeamSpineShape::mirrored_c_beam, piece_length,
                                                  piece_start, piece_end, BEAM_EDGE_TRIM, BEAM_WIDTH, BEAM_HEIGHT, BEAM_WALL_THICKNESS,
                                                  -BEAM_LATERAL_OFFSET, BEAM_VERTICAL_OFFSET);
            BoxSpineSettings second_settings{.start_cap = previous_cap, .end_cap = next_cap};
            lod_set.set().add_beam_box_spine_lods(job_state, table, track, context, &second_settings, BeamSpineShape::c_beam, piece_length,
                                                  piece_start, piece_end, BEAM_EDGE_TRIM, BEAM_WIDTH, BEAM_HEIGHT, BEAM_WALL_THICKNESS,
                                                  BEAM_LATERAL_OFFSET, BEAM_VERTICAL_OFFSET);
        } else {
            auto flags = TubeFlag::spine;
            lod_set.set().add_tube_lods(job_state, table, track, context, &flags, piece_length, piece_start, piece_end, rail_clearance, 0.0f,
                                        rail_height, 0.0, 0.0);
        }
        auto const weight = spine_weight(segment);
        auto cross_tie_flags = cross_tie_flags_value;
        auto* const segment_object = static_cast<FinalRenderSegment*>(lod_set.set().shared_object());
        segment_object->add_cross_ties(job_state, table, track,
                                       const_cast<Segment*>(segment), context, &cross_tie_flags,
                                       &cross_tie_params, piece_length, piece_start, piece_end,
                                       static_cast<double>(weight), 0.0);
    }
    track->attach_lod_set(job_state, table, &lod_set.set());
}

namespace {
constexpr float BRAKE_DISTANCE_LIMIT = 0.36f;

constexpr float WIDE_INNER_RADIUS = 0.29f;

constexpr float WIDE_HEIGHT = -0.39f;

constexpr float RADIUS_GROWTH = 0.08f;

constexpr float FLANGE_HEIGHT = 0.018f;

constexpr float SINGLE_FLANGE_HEIGHT = 0.048f;

constexpr std::int32_t FLANGE_COUNT = 20;
}

void VekomaMK1100V2TrackStyle::build_tie_step(TrackMeshContext const* context) const {
    auto* const mutable_context = const_cast<TrackMeshContext*>(context);
    auto* const builder = context->builder;
    auto const make_flange_parameters = [](bool places_bolts) -> BoltFlangeParameters {
        return {.start_angle = engine::radians(90.0f),
                .bolt_size = 0.0f,
                .diameter_override = 0.1f,
                .reversed = false,
                .adds_wedge_heads = false,
                .places_bolts = places_bolts,
                .skips_plate = true,
                .sinks_into_tube = true,
                .low_render_layer = false,
                .overrides_diameter = false};
    };
    auto const curvature = [&] {
        auto const step_begin = context->step_begin;
        auto const* const track = context->track;
        auto const track_length = track->trace_length(TrackTrace::center);
        auto const before = advance_track_position(track->is_closed_circuit(), false, track_length, step_begin, -0.5);
        auto const after = advance_track_position(track->is_closed_circuit(), false, track_length, step_begin, 0.5);
        engine::Matrix4x3rm<double> before_frame;
        engine::Matrix4x3rm<double> after_frame;
        track->frame_at_distance(TrackTrace::center, before, true, before_frame);
        track->frame_at_distance(TrackTrace::center, after, true, after_frame);
        return curvature_between(before_frame, after_frame, 1.0);
    }().y;
    auto const* const params = static_cast<CustomCrossTieParams const*>(context->options);
    auto const has_brake_ties = params != nullptr && params->has_brake_ties;
    auto const first_tire_protection = params != nullptr && params->places_first_tire_protection;
    auto const second_tire_protection = params != nullptr && params->places_second_tire_protection;
    auto const previous_slot = context->previous_slot;
    auto const current_slot = context->current_slot;
    auto const next_slot = context->next_slot;
    auto const open_start = context->open_start;
    auto const open_end = context->open_end;
    auto const at_piece_start = context->at_piece_start;
    auto const at_piece_end = context->at_piece_end;
    auto const inner_radius = current_slot == 1 ? WIDE_INNER_RADIUS : 0.2f;
    auto const height = current_slot == 1 ? WIDE_HEIGHT : -0.3f;
    auto const ends_with_bolts = at_piece_end && !open_end && next_slot != 3;
    auto const starts_with_bolts = at_piece_start && !open_start && previous_slot != 3;
    ModelPlacementParameters full_bolt_parameters;
    full_bolt_parameters.places_bolts = true;
    ModelPlacementParameters start_parameters;
    start_parameters.places_bolts = starts_with_bolts;
    ModelPlacementParameters end_parameters;
    end_parameters.places_bolts = ends_with_bolts;
    end_parameters.first_bolt_option = true;
    auto const trench = curvature < -0x1.99999ap-6;
    auto const place = [&](char const* path_text, ModelPlacementParameters const& parameters) {
        engine::FilePath const path(path_text);
        place_model(context, &path, &parameters);
    };
    auto const place_default = [&](char const* path_text) {
        engine::FilePath const path(path_text);
        ModelPlacementParameters const parameters;
        place_model(context, &path, &parameters);
    };
    auto const place_tire_protection = [&](engine::Matrix4x3rm<float> const& frame, bool rotated) {
        builder->push_matrix();
        builder->set_matrix(frame);
        if (rotated) {
            builder->rotate_around_y(engine::radians(180.0f));
        }
        place("mk1100_tire_protection_special_tie.lwo", full_bolt_parameters);
        builder->pop_matrix();
    };
    auto const place_cbeam_start = [&](bool thick, ModelPlacementParameters const& parameters) {
        if (thick) {
            if (trench) {
                place("mk1100_cbeam_tie_thick_start_trench_best.lwo", parameters);
            } else {
                place("mk1100_cbeam_tie_thick_start_best.lwo", parameters);
            }
            return;
        }
        if (trench) {
            place("mk1100_cbeam_tie_start_trench_best.lwo", parameters);
        } else {
            place("mk1100_cbeam_tie_start_best.lwo", parameters);
        }
    };
    auto const place_thick_start = [&](ModelPlacementParameters const& parameters) {
        if (trench) {
            place("mk1100_tie_thick_start_trench_best.lwo", parameters);
        } else {
            place("mk1100_tie_thick_start_best.lwo", parameters);
        }
    };
    auto const place_plain_start = [&](ModelPlacementParameters const& parameters) {
        if (trench) {
            place("mk1100_tie_start_trench_best.lwo", parameters);
        } else {
            place("mk1100_tie_start_best.lwo", parameters);
        }
    };
    auto const place_nut = [&](BoltFlangeParameters const& flange_parameters, float y, float flange_height_value, float radius, float inner) {
        auto* const material = context->output->tie_material();
        mutable_context->place_nut_flange(FLANGE_COUNT, material, &flange_parameters, 0.0f, y, flange_height_value, radius, inner);
    };
    auto const place_bolt = [&](BoltFlangeParameters const& flange_parameters, float y, float flange_height_value, float radius, float inner) {
        auto* const material = context->output->tie_material();
        mutable_context->place_bolt_flange(FLANGE_COUNT, material, &flange_parameters, 0.0f, y, flange_height_value, radius, inner);
    };
    if (current_slot == 2) {
        if (at_piece_start) {
            place_cbeam_start(previous_slot == 1, start_parameters);
            if (first_tire_protection) {
                place_tire_protection(params->first_frame, false);
            }
            return;
        }
        if (at_piece_end) {
            builder->push_matrix();
            builder->rotate_around_y(engine::radians(180.0f));
            place_cbeam_start(next_slot == 1, end_parameters);
            builder->pop_matrix();
            if (second_tire_protection) {
                place_tire_protection(params->second_frame, true);
            }
            return;
        }
        if (!has_brake_ties) {
            if (trench) {
                place("mk1100_cbeam_tie_trench_best.lwo", full_bolt_parameters);
            } else {
                place("mk1100_cbeam_tie_best.lwo", full_bolt_parameters);
            }
            return;
        }
        auto first_in_range = true;
        if (first_tire_protection) {
            first_in_range = !(engine::squared_length(engine::to_translation(params->first_frame) - engine::to_translation(context->frame)) < BRAKE_DISTANCE_LIMIT);
        }
        if (second_tire_protection) {
            if (engine::squared_length(engine::to_translation(params->second_frame) - engine::to_translation(context->frame)) < BRAKE_DISTANCE_LIMIT || !first_in_range) {
                return;
            }
        } else if (!first_in_range) {
            return;
        }
        place("mk1100_cbeam_tie_brake_best.lwo", full_bolt_parameters);
        place("mk1100_friction_tire_protection_support.lwo", full_bolt_parameters);
        return;
    }
    if (at_piece_start) {
        if (open_start) {
            return;
        }
        auto const flange_parameters = make_flange_parameters(starts_with_bolts ? 1 : 0);
        if (previous_slot == 2) {
            place_cbeam_start(current_slot == 1, start_parameters);
            auto const radius = inner_radius + RADIUS_GROWTH;
            place_nut(flange_parameters, height, FLANGE_HEIGHT, radius, inner_radius);
            place_bolt(flange_parameters, height, FLANGE_HEIGHT, radius, inner_radius);
            return;
        }
        if (current_slot == 1 || previous_slot == 1) {
            place_thick_start(start_parameters);
            if (previous_slot == 1 && current_slot != 1) {
                builder->push_matrix();
                builder->rotate_around_y(engine::radians(180.0f));
                place("mk1100_tie_thick_to_lean.lwo", start_parameters);
                builder->pop_matrix();
            }
        } else {
            place_plain_start(start_parameters);
        }
        auto const previous_inner_radius = previous_slot == 1 ? WIDE_INNER_RADIUS : inner_radius;
        auto const previous_height = previous_slot == 1 ? WIDE_HEIGHT : height;
        place_nut(flange_parameters, previous_height, SINGLE_FLANGE_HEIGHT, previous_inner_radius + RADIUS_GROWTH, previous_inner_radius);
        return;
    }
    if (at_piece_end) {
        if (open_end) {
            return;
        }
        auto const flange_parameters = make_flange_parameters(ends_with_bolts ? 1 : 0);
        if (next_slot == 2) {
            builder->push_matrix();
            builder->rotate_around_y(engine::radians(180.0f));
            place_cbeam_start(current_slot == 1, end_parameters);
            builder->pop_matrix();
            auto const radius = inner_radius + RADIUS_GROWTH;
            place_bolt(flange_parameters, height, FLANGE_HEIGHT, radius, inner_radius);
            place_nut(flange_parameters, height, FLANGE_HEIGHT, radius, inner_radius);
            return;
        }
        if (current_slot == 1 || next_slot == 1) {
            builder->push_matrix();
            builder->rotate_around_y(engine::radians(180.0f));
            place_thick_start(end_parameters);
            builder->pop_matrix();
            if (next_slot == 1 && current_slot != 1) {
                place("mk1100_tie_thick_to_lean.lwo", start_parameters);
            }
        } else {
            builder->push_matrix();
            builder->rotate_around_y(engine::radians(180.0f));
            place_plain_start(end_parameters);
            builder->pop_matrix();
        }
        auto const next_inner_radius = next_slot == 1 ? WIDE_INNER_RADIUS : inner_radius;
        auto const next_height = next_slot == 1 ? WIDE_HEIGHT : height;
        place_bolt(flange_parameters, next_height, SINGLE_FLANGE_HEIGHT, next_inner_radius + RADIUS_GROWTH, next_inner_radius);
        return;
    }
    auto const thick = current_slot == 1;
    if (context->level != TrackMeshLevel::highest && context->level != TrackMeshLevel::high) {
        place_default("mk1100_tie_beam_norm.lwo");
        if (thick) {
            place_default("mk1100_tie_thick_norm.lwo");
        } else {
            place_default("mk1100_tie_norm.lwo");
        }
        return;
    }
    if (trench) {
        place_default("mk1100_tie_beam_trench_best.lwo");
        if (thick) {
            place_default("mk1100_tie_thick_trench_best.lwo");
        } else {
            place_default("mk1100_tie_trench_best.lwo");
        }
        return;
    }
    place_default("mk1100_tie_beam_best.lwo");
    if (thick) {
        place_default("mk1100_tie_thick_best.lwo");
    } else {
        place_default("mk1100_tie_best.lwo");
    }
}
}
