#include "nolimits/final_cross_ties.hpp"

#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/coaster_style_settings.hpp"
#include "nolimits/creation_mesh.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/creation_mesh_builder_scope.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_element.hpp"
#include "nolimits/final_render_model_flags.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/special_track_parameters.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_attachment.hpp"
#include "nolimits/track_distance.hpp"
#include "nolimits/track_mesh_output.hpp"
#include "nolimits/track_mesh_steps.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/track_tools.hpp"

#include <array>
#include <cmath>
#include <cstdint>

namespace nolimits {
namespace {
constexpr std::array<CrossTieFlag, 4> LEVEL_SECONDARY_MESH_FLAGS = {CrossTieFlag::level_zero_secondary_mesh, CrossTieFlag::level_one_secondary_mesh,
                                                                    CrossTieFlag::level_two_secondary_mesh, CrossTieFlag::level_three_secondary_mesh};
}

FinalCrossTies::FinalCrossTies(engine::JobState* job_state, PathTable* render_style, Track const* track, void*,
                                   TrackSegmentBuildContext const* settings, std::int32_t level, CrossTieFlag* flags, double range_length,
                                   double range_begin, double range_end, double segment_length, double margin, engine::BaseObject* options,
                                   bool apply_instancing_flags, TrackAttachmentCollection const* attachments, TrackStyle* track_style) {
    TrackMeshOutput output(render_style);
    CreationMeshBuilderScope builder_scope;
    auto* const builder = &builder_scope.builder;
    TieStepCarry carry;
    auto const flag_bits = *flags;
    auto const track_length = track->trace_length(TrackTrace::center);
    auto const builds_secondary_mesh = static_cast<std::uint32_t>(level) < LEVEL_SECONDARY_MESH_FLAGS.size() && has_flag(*flags, LEVEL_SECONDARY_MESH_FLAGS[level]);
    sky_light_varies = false;
    auto const style_extent = track_style->core.cross_tie_open_end_margin;
    auto const first_margin = (settings->open_start ? style_extent : -0.0) + margin;
    auto const second_margin = (settings->open_end ? style_extent : -0.0) + margin;
    if (first_margin + second_margin < range_length) {
        auto const spacing = track_style->core.cross_tie_run_step;
        auto const closed_circuit = track->is_closed_circuit();
        auto const begin = advance_track_position(closed_circuit, false, track_length, range_begin, first_margin);
        auto const end = advance_track_position(closed_circuit, false, track_length, range_end, -second_margin);
        auto const length = track_distance_ahead(begin >= end && closed_circuit, closed_circuit, track_length, begin, end);
        auto const count = segment_count(SegmentRounding::nearest, length, spacing);
        TrackAttachmentMatch previous = {};
        TrackAttachmentMatch current = {};
        if (count >= 0) {
            auto have_previous = false;
            auto interior_count = std::uint64_t{0};
            auto previous_end = 0.0;
            auto boundary = 0.0;
            auto first_requested = true;
            auto index = 0;
            do {
                auto const previous_boundary = boundary;
                boundary = segment_boundary_position(index, count, track_length, length, begin, end);
                auto const skipped = has_flag(flag_bits, CrossTieFlag::ignores_end_attachments) && (static_cast<std::uint32_t>(index) < 2 || index >= count - 1);
                if (skipped) {
                    current = {};
                } else {
                    auto const mode = TrackAttachmentSide::ties;
                    current = attachments->find_span(&mode, true, boundary, 0.0, length, begin);
                }
                if (current.type == TrackAttachmentType::none) {
                    auto const was_previous = have_previous;
                    if (was_previous) {
                        interior_count += 1;
                    } else {
                        previous_end = boundary;
                        first_requested = boundary == begin ? first_requested : false;
                    }
                    have_previous = true;
                } else if (!have_previous) {
                    previous = current;
                } else if (interior_count == 0) {
                    have_previous = false;
                    first_requested = false;
                } else {
                    auto local_flags = *flags;
                    build_track_mesh_steps(job_state, render_style, &output, builder, track, track_length, previous_end,
                                           previous_boundary, segment_length, range_begin, range_length, first_requested, false, level,
                                           &local_flags, settings, options, &previous, &current, &carry, track_style);
                    interior_count = 0;
                    have_previous = false;
                    first_requested = false;
                    previous = current;
                }
                index += 1;
            } while (count + 1 != index);
            if (have_previous && interior_count != 0) {
                auto local_flags = *flags;
                build_track_mesh_steps(job_state, render_style, &output, builder, track, track_length, previous_end, end,
                                       segment_length, range_begin, range_length, first_requested, true, level, &local_flags, settings,
                                       options, &previous, &current, &carry, track_style);
            }
        }
    }
    if (builder->vertex_count() != 0) {
        auto* const model = new engine::Model();
        engine::IntrusivePointer<engine::Model> model_holder{model};
        model->add_mesh(builder->mesh.get());
        model->update_material_list();
        auto* const style_settings = const_cast<CoasterStyleSettings*>(&settings->settings());
        auto material = track_style->pattern_texture(style_settings, true);
        auto const model_flag_bits = *flags;
        auto const color_map_only = (model_flag_bits & (CrossTieFlag::color_map | CrossTieFlag::texture)) == CrossTieFlag::color_map;
        auto const textured = material != nullptr ? !color_map_only : has_flag(model_flag_bits, CrossTieFlag::texture);
        FinalRenderModelFlags model_flags = {};
        model_flags.ties_without_color_map = !has_flag(model_flag_bits, CrossTieFlag::color_map);
        model_flags.ties_as_flat_color = !textured;
        model_flags.sky_light_varies = sky_light_varies;
        create_final_render_objects_from_model(job_state, render_style, model, style_settings, &model_flags, material);
        engine::ShaderFlag attach_flags{};
        attach_model(job_state, render_style, model, &attach_flags, level, apply_instancing_flags);
        if (builder->mesh != nullptr && builds_secondary_mesh) {
            auto const secondary_mesh = builder->mesh->create_secondary_mesh(false);
            set_mesh_reference(secondary_mesh.get());
        }
    }
}

namespace {
struct StepCounts {
    std::int32_t count;
    std::int32_t alternative_count;
};

std::int32_t rounded_ratio(double ratio) {
    auto const half = ratio >= 0 ? 0.5 : -0x1.ffffffffffffcp-2;
    return static_cast<std::int32_t>(ratio + half);
}

StepCounts floored_counts(CrossTieFlag flag_bits, std::int32_t count, double remaining, double segment_length) {
    if (remaining >= 0.0) {
        count = count + static_cast<std::int32_t>(std::floor(remaining / segment_length)) + 1;
    }
    auto const reduced = count - (((count & 1) == 0 && count > 0) ? 1 : 0);
    auto const chosen = has_flag(flag_bits, CrossTieFlag::odd_step_count) ? reduced : count;
    return {.count = chosen, .alternative_count = chosen};
}

StepCounts remainder_adjusted_counts(CrossTieFlag flag_bits, std::int32_t count, bool greater) {
    if (has_flag(flag_bits, CrossTieFlag::step_count_one_modulo_four)) {
        switch (count % 4) {
        case 0:
            count += 1;
            break;
        case 2:
            count -= 1;
            break;
        case 3:
            count += greater ? -2 : 2;
            break;
        default:
            break;
        }
    }
    return {.count = count, .alternative_count = 2};
}

StepCounts two_step_counts(CrossTieFlag flag_bits, std::int32_t candidate, bool any_requested) {
    auto const two_steps = candidate == 2 && has_flag(flag_bits, CrossTieFlag::allows_two_steps) && any_requested;
    return {.count = two_steps ? 2 : candidate + 1, .alternative_count = 2};
}

StepCounts rounded_counts(CrossTieFlag flag_bits, std::int32_t count, double remaining, double segment_length, bool any_requested) {
    auto const odd_count = has_flag(flag_bits, CrossTieFlag::odd_step_count);
    auto const one_modulo_four = has_flag(flag_bits, CrossTieFlag::step_count_one_modulo_four);
    if (!(remaining > segment_length * -0.5)) {
        if (!odd_count || (count & 1) != 0 || one_modulo_four) {
            return remainder_adjusted_counts(flag_bits, count, false);
        }
        return two_step_counts(flag_bits, count, any_requested);
    }
    auto const ratio = std::fmax(remaining, 0.0) / segment_length;
    auto const floor_count = static_cast<std::int32_t>(std::floor(ratio));
    auto const rounded_count = rounded_ratio(ratio);
    auto const greater = rounded_count > floor_count;
    auto const candidate = count + rounded_count + 1;
    if (!odd_count || (candidate & 1) != 0 || one_modulo_four) {
        return remainder_adjusted_counts(flag_bits, candidate, greater);
    }
    if (rounded_count > floor_count) {
        return {.count = candidate > 0 ? count + rounded_count : candidate, .alternative_count = 2};
    }
    return two_step_counts(flag_bits, candidate, any_requested);
}
}

void FinalCrossTies::build_track_mesh_steps(engine::JobState* job_state, PathTable* render_style, TrackMeshOutput* output,
                                              CreationMeshBuilder* builder, Track const* track, double track_length, double begin, double end,
                                              double segment_length, double range_begin, double range_length, bool first_requested, bool second_requested,
                                              std::int32_t level, CrossTieFlag* flags, TrackSegmentBuildContext const* settings, engine::BaseObject* options,
                                              TrackAttachmentMatch const* first_position, TrackAttachmentMatch const* second_position, TieStepCarry* carry,
                                              TrackStyle* track_style) {
    auto const wrap_around = begin >= end ? track->is_closed_circuit() : false;
    auto const length = track_distance_ahead(wrap_around, track->is_closed_circuit(), track_length, begin, end);
    auto const flag_bits = *flags;
    auto const* const coaster = track->coaster();
    auto* const coaster_style = coaster->style.get();
    auto const four_dimensional = coaster_style->four_dimensional;

    TrackMeshContext context;
    context.flags = {};
    context.step_begin = 0;
    context.job_state = job_state;
    context.builder = builder;
    context.render_style = render_style;
    context.output = output;
    context.track = track;
    context.carry = carry;
    context.target = {
        .track_host = track,
        .render_entities = nullptr,
        .children = nullptr,
        .parent = nullptr,
    };
    context.sky_light_factor = 1.0f;

    if (first_position->type != TrackAttachmentType::none) {
        track->single_precision_frame_at_distance(TrackTrace::center, first_position->trace_distance, false, context.first_range_frame);
    } else {
        context.first_range_frame = engine::Matrix4x3rm<float>::identity();
    }
    if (second_position->type != TrackAttachmentType::none) {
        track->single_precision_frame_at_distance(TrackTrace::center, second_position->trace_distance, false, context.second_range_frame);
    } else {
        context.second_range_frame = engine::Matrix4x3rm<float>::identity();
    }

    auto const& coaster_settings = coaster->style_settings;
    context.no_paint_metal = coaster_settings.no_paint && coaster_settings.no_paint_metal;
    context.options = options;
    context.flags = *flags;
    context.level = static_cast<TrackMeshLevel>(level);
    context.current_slot = settings->current_slot;
    context.next_slot = settings->next_slot;
    context.four_dimensional_parameter = 0;
    context.first_range_type = first_position->type;
    context.second_range_type = second_position->type;
    context.chain_lift = settings->chain_lift;
    context.anti_rollback = settings->anti_rollback;
    context.previous_slot = settings->previous_slot;
    context.sky_light_factor = 1.0f;
    context.end_frame_skewed = false;
    context.frame_skewed = false;
    context.start_frame_skewed = false;

    if (!(length > 0)) {
        return;
    }

    auto const not_first = !first_requested;
    auto const not_second = !second_requested;
    auto const ties_at_ends = has_flag(flag_bits, CrossTieFlag::ties_at_ends);
    auto const first_step_skipped = !ties_at_ends || not_first;
    auto const last_step_skipped = !ties_at_ends || not_second;
    auto const after_first = first_step_skipped ? length : length - segment_length * 0.5;
    auto const remaining = last_step_skipped ? after_first : after_first - segment_length * 0.5;
    auto count = last_step_skipped ? (first_step_skipped ? 0 : 1) : (first_step_skipped ? 1 : 2);
    auto alternative_count = 2;
    auto const floored_count = has_flag(flag_bits, CrossTieFlag::floored_step_count);
    if (floored_count) {
        auto const counts = floored_counts(flag_bits, count, remaining, segment_length);
        count = counts.count;
        alternative_count = counts.alternative_count;
    } else {
        auto const counts = rounded_counts(flag_bits, count, remaining, segment_length, first_requested || second_requested);
        count = counts.count;
        alternative_count = counts.alternative_count;
    }

    auto const reported_count = track_style->step_count_override(settings->current_slot, first_requested, second_requested,
                                                                first_position, second_position, length, segment_length);
    auto const odd_count_without_two_steps =
        (flag_bits & (CrossTieFlag::odd_step_count | CrossTieFlag::allows_two_steps)) == CrossTieFlag::odd_step_count;
    auto selected_count = first_requested && second_requested && count < 2 && !odd_count_without_two_steps ? alternative_count : count;
    auto const single_step = has_flag(flag_bits, CrossTieFlag::single_step);
    if (single_step) {
        selected_count = 1;
    }
    auto const steps = reported_count < 0 ? selected_count : reported_count;

    auto first_step_length = length;
    auto penultimate_step_length = segment_length;
    auto middle_step_length = 0.0;
    auto position = begin;
    if (steps == 1) {
        penultimate_step_length = 0;
        auto const first_trimmed = not_first || single_step;
        auto const second_trimmed = not_second || single_step;
        if (first_trimmed) {
            if (second_trimmed) {
                position = advance_track_position(track->is_closed_circuit(), false, track_length, position, first_step_length * 0.5);
            } else {
                position = end;
            }
        }
        first_step_length = 0;
        middle_step_length = 0;
    } else if (steps == 2) {
        if (floored_count && (not_second || first_step_skipped)) {
            if (first_step_skipped) {
                auto const distance = last_step_skipped ? (first_step_length - penultimate_step_length) * 0.5
                                                        : first_step_length - penultimate_step_length;
                position = advance_track_position(track->is_closed_circuit(), false, track_length, position, distance);
            }
            first_step_length = penultimate_step_length;
            middle_step_length = penultimate_step_length;
        } else {
            penultimate_step_length = first_step_length;
            middle_step_length = first_step_length;
        }
    } else {
        if (steps < 3 || floored_count) {
            return;
        }
        if (!(not_second || first_step_skipped)) {
            middle_step_length = length / static_cast<double>(steps - 2);
            penultimate_step_length = middle_step_length * 0.5;
            first_step_length = penultimate_step_length;
        } else if (!first_step_skipped) {
            if (has_flag(flag_bits, CrossTieFlag::half_spaced_end_step)) {
                auto const half_spacing = penultimate_step_length * 0.5;
                first_step_length = half_spacing < length ? half_spacing : length;
                penultimate_step_length = (length - first_step_length) / static_cast<double>(steps - 2);
            } else {
                penultimate_step_length = length / (static_cast<double>(steps) + -1.5);
                first_step_length = penultimate_step_length * 0.5;
            }
            middle_step_length = penultimate_step_length;
        } else if (!last_step_skipped) {
            if (has_flag(flag_bits, CrossTieFlag::half_spaced_end_step)) {
                auto const half_spacing = penultimate_step_length * 0.5;
                penultimate_step_length = half_spacing < length ? half_spacing : length;
                first_step_length = (length - penultimate_step_length) / static_cast<double>(steps - 2);
            } else {
                first_step_length = length / (static_cast<double>(steps) + -1.5);
                penultimate_step_length = first_step_length * 0.5;
            }
            middle_step_length = first_step_length;
        } else {
            penultimate_step_length = length / static_cast<double>(steps - 1);
            first_step_length = penultimate_step_length;
            middle_step_length = penultimate_step_length;
        }
    }

    auto const suppresses_skew = has_flag(flag_bits, CrossTieFlag::suppresses_skew);
    auto const skews_end_steps = has_flag(flag_bits, CrossTieFlag::skews_end_steps);
    auto const first_not_skewed = not_first || suppresses_skew;
    auto const world_space = !has_flag(flag_bits, CrossTieFlag::local_space);
    auto index = 0;
    do {
        auto const step_begin = position;
        auto const offset_from_end = index - steps;
        auto const step_length = index == 0 ? first_step_length : (offset_from_end == -2 ? penultimate_step_length : middle_step_length);
        context.step_index = index;
        context.step_count = steps;
        context.step_begin = step_begin;
        auto const closed_before = track->is_closed_circuit();
        context.distance_into_range = track_distance_ahead(closed_before && step_begin < range_begin, track->is_closed_circuit(), track_length,
                                                           range_begin, step_begin);
        context.range_length = range_length;
        context.step_length = step_length;
        position = advance_track_position(track->is_closed_circuit(), false, track_length, step_begin, step_length);
        context.at_first_step = index == 0;
        context.at_last_step = offset_from_end == -1;
        auto end_frame_ready = false;
        if (index != 0) {
            context.start_frame = context.frame;
            context.frame = context.end_frame;
            auto const previous_frame_skewed = context.frame_skewed;
            context.frame_skewed = context.end_frame_skewed;
            context.start_frame_skewed = previous_frame_skewed;
            end_frame_ready = offset_from_end == -1;
        } else {
            track->single_precision_frame_at_distance(TrackTrace::center, step_begin, world_space, context.frame);
            context.frame_skewed = false;
            auto skewed = false;
            if (!first_not_skewed && settings->start_skew != 0.0) {
                skew_around_y(context.frame, static_cast<float>(settings->start_skew));
                skewed = true;
                context.frame_skewed = true;
            }
            context.start_frame = context.frame;
            context.start_frame_skewed = skewed;
            if (steps == 1) {
                context.end_frame = context.frame;
                context.end_frame_skewed = skewed;
                end_frame_ready = true;
            }
        }
        if (!end_frame_ready) {
            track->single_precision_frame_at_distance(TrackTrace::center, position, world_space, context.end_frame);
            auto const end_unskewed = offset_from_end != -2 || suppresses_skew || not_second;
            context.end_frame_skewed = false;
            auto skewed_end = false;
            if (!end_unskewed && settings->end_skew != 0.0) {
                skew_around_y(context.end_frame, static_cast<float>(settings->end_skew));
                skewed_end = true;
            }
            if (!skewed_end) {
                auto const start_unskewed = !skews_end_steps || index != 0 || not_first;
                if (!start_unskewed && settings->start_skew != 0.0) {
                    auto const shear_factor = track_style->special_tracks.second_cross_tie_shear_factor;
                    skew_around_y(context.end_frame, static_cast<float>(settings->start_skew * shear_factor));
                    skewed_end = true;
                }
            }
            if (!skewed_end) {
                auto const end_steps_unskewed = !skews_end_steps || offset_from_end != -3 || not_second;
                if (!end_steps_unskewed && settings->end_skew != 0.0) {
                    auto const shear_factor = track_style->special_tracks.second_cross_tie_shear_factor;
                    skew_around_y(context.end_frame, static_cast<float>(settings->end_skew * shear_factor));
                    skewed_end = true;
                }
            }
            if (skewed_end) {
                context.end_frame_skewed = true;
            }
        }
        if (four_dimensional) {
            track->step_attributes_at_distance(TrackTrace::center, step_begin, &context.four_dimensional_parameter, nullptr);
            context.four_dimensional_parameter = coaster_style->mapped_four_dimensional_parameter(context.four_dimensional_parameter, coaster->four_dimensional_center);
        }
        auto const sky_light_changed = builder->apply_track_sky_light(track, TrackTrace::center, step_begin, &context.sky_light_factor);
        if (sky_light_changed) {
            sky_light_varies = true;
        } else {
            context.sky_light_factor = 1.0f;
        }
        auto const skipped = (has_flag(flag_bits, CrossTieFlag::skips_first_step) && index == 0) ||
                             (has_flag(flag_bits, CrossTieFlag::skips_last_step) && offset_from_end == -1);
        if (!skipped) {
            context.first_requested = first_requested;
            context.second_requested = second_requested;
            context.at_piece_start = first_requested && index == 0;
            context.at_piece_end = second_requested && offset_from_end == -1;
            context.open_start = first_requested && settings->open_start;
            context.open_end = second_requested && settings->open_end;
            context.sky_light_varies = sky_light_changed;
            context.texture_offset_position = {.x = context.frame.rows[0][3] * 10.0f,
                                               .y = context.frame.rows[1][3] * 10.0f,
                                               .z = context.frame.rows[2][3] * 10.0f};
            auto const normalizes_vectors = builder->normalizes_vectors;
            builder->normalizes_vectors = true;
            track_style->build_transformed(&context);
            builder->normalizes_vectors = normalizes_vectors;
        }
        index += 1;
    } while (steps != index);
}
}
