#include "nolimits/support_beams_build.hpp"

#include "engine/allege.hpp"
#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "engine/scalar_math.hpp"
#include "engine/scene_model.hpp"
#include "engine/value_noise.hpp"
#include "nolimits/creation_mesh_builder_scope.hpp"
#include "nolimits/final_render_module.hpp"
#include "nolimits/material_texture_path.hpp"
#include "nolimits/support_footer.hpp"
#include "nolimits/support_level_geometry.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/track_distance.hpp"
#include "nolimits/track_lod_materials.hpp"

#include <array>
#include <cfloat>
#include <cmath>
#include <cstdint>

namespace nolimits {
namespace {

constexpr auto NEGATIVE_ROUNDING_OFFSET_DOUBLE = -0x1.ffffffffffffcp-2;
constexpr auto MINIMUM_TILT_ANGLE = 0.001f;
constexpr auto FIRST_DISTANCE_LIMIT = 225.0f;
constexpr auto SECOND_DISTANCE_LIMIT = 2025.0f;
constexpr std::uint32_t MAXIMUM_VERTEX_COUNT = 0x2711;
constexpr std::int32_t MINIMUM_STEP_COUNT = 4;
constexpr std::int32_t MAXIMUM_STEP_COUNT = 32;

constexpr std::uint32_t flag_closed = 0x20;
constexpr std::uint32_t flag_cut_by_first_plane = 0x100;
constexpr std::uint32_t flag_lowered_by_second_plane = 0x1000;
constexpr std::uint32_t flag_raised_by_second_plane = 0x2000;
constexpr std::uint32_t start_cap_flags = 0x40c;
constexpr std::uint32_t start_cap_cut_flags = 0x50c;
constexpr std::uint32_t end_cap_flags = 0xc04;
constexpr std::uint32_t end_cap_cut_flags = 0xd04;

std::int32_t rounded_lattice_coordinate(float component, double divisor) {
    auto const scaled = static_cast<double>(component) / divisor;
    auto const offset = !(scaled >= 0.0) ? NEGATIVE_ROUNDING_OFFSET_DOUBLE : 0.5;
    return static_cast<std::int32_t>(scaled + offset);
}

engine::IntrusivePointer<engine::RefObject> cable_material(PathTable* table, engine::JobState* job_state, SupportFooterColor const* color) {
    MaterialTexturePath texture;
    {
        engine::FilePath text("base:data/textures/tools/steelcable.png");
        texture.path.assign_moved(text);
    }
    texture.surface_type = 0;
    texture.color = static_cast<std::uint32_t>(color->color);
    std::uint16_t const material_flags = 0;
    return cached_file_material(table, job_state, nullptr, &texture, &material_flags);
}

float rounded_half_angle(float angle) {
    auto const offset = angle > 0.0f ? -engine::radians(90.0f) : engine::radians(90.0f);
    return (offset + angle) * 0.5f;
}

void build_support_tube_level(engine::JobState* job_state, TrackLodMesh* level, PathTable* table, BeamType type, std::int32_t step_count,
                              std::int32_t cap_mode, bool has_secondary_mesh, SupportFooterColor const* color, float diameter, float start_angle,
                              float end_angle, engine::Vector3<float> const* start, engine::Vector3<float> const* end, bool requested_start_cap,
                              bool requested_end_cap, engine::Vector3<float> const* start_axis, bool start_rounded, engine::Vector3<float> const* end_axis,
                              bool end_rounded, bool repeats_texture, std::int32_t level_of_detail) {
    if (level->mesh != nullptr) {
        return;
    }
    auto const keeps_caps = !(static_cast<double>(diameter) < 0.03 && level_of_detail >= 1);
    auto const start_cap = requested_start_cap && keeps_caps;
    auto const end_cap = requested_end_cap && keeps_caps;
    auto const tinted = color->tinted;
    level->has_secondary_mesh = has_secondary_mesh;
    auto const segment_hint_quotient = diameter / 0.015f;
    auto const segment_hint = std::ceil(segment_hint_quotient + segment_hint_quotient);
    auto const diameter_ceiling = std::ceil(diameter + diameter);
    auto turn_per_ring = static_cast<double>(1.0f / diameter_ceiling) * engine::radians(360.0);
    if (!tinted) {
        turn_per_ring = 0x1.921fb54442d18p4;
    }
    auto const segment_hint_turn = static_cast<double>(3.0f / segment_hint) * engine::radians(360.0);
    auto const selected_turn = type != BeamType::steel_cable ? turn_per_ring : segment_hint_turn;
    auto const difference = *end - *start;
    auto length_float = engine::length(difference);
    engine::Vector3<float> direction;
    if (length_float < 0x1p-22f) {
        length_float = 0;
    } else {
        auto const inverse_length = 1.0f / length_float;
        direction = {.x = difference.x * inverse_length, .y = difference.y * inverse_length, .z = difference.z * inverse_length};
    }
    auto const length = static_cast<double>(length_float);
    if (length < 0.001) {
        return;
    }
    auto const radius = static_cast<double>(diameter) * 0.5;
    auto const repeats = tinted || repeats_texture;
    auto const arc_length_scale = radius * selected_turn;
    auto const step_angle = engine::radians(360.0f) / static_cast<float>(step_count);
    CreationMeshBuilderScope scope;
    auto& builder = scope.builder;
    auto const ring_hint = length / arc_length_scale;
    auto const ring_offset = !(ring_hint >= 0.0) ? NEGATIVE_ROUNDING_OFFSET_DOUBLE : 0.5;
    auto const ring_estimate = static_cast<std::int32_t>(ring_hint + ring_offset);
    auto const ring_count = ring_estimate > 1 ? ring_estimate : 1;
    std::int32_t ring_segments = repeats ? 1 : ring_count;
    auto const texture_repeat = repeats ? static_cast<float>(ring_count) : 1.0f;
    auto const closed = static_cast<std::uint32_t>(cap_mode - 1) < 2U;
    auto const ring_vertices = static_cast<std::uint32_t>(step_count) + (closed ? 1U : 0U);
    auto vertices = static_cast<std::uint32_t>(step_count) + (ring_vertices + ring_vertices * static_cast<std::uint32_t>(ring_segments)) +
                    (closed ? 1U : 0U);
    for (;;) {
        vertices -= ring_vertices;
        if (vertices < MAXIMUM_VERTEX_COUNT) {
            break;
        }
        --ring_segments;
        if (ring_segments == 0) {
            return;
        }
    }
    if (step_count < 3) {
        return;
    }
    engine::Matrix4x3rm<float> frame;
    frame_between_points(*start, *end, frame, nullptr, nullptr, 0.0f);
    auto const end_point = *end;
    auto const start_skipped = !(std::fabs(start_angle) >= MINIMUM_TILT_ANGLE) || !(std::fabs(start_angle) <= engine::radians(89.0f));
    engine::Vector3<float> start_tilt;
    engine::Vector3<float> start_rounded_tilt;
    engine::Vector3<float> end_tilt;
    engine::Vector3<float> end_rounded_tilt;
    auto const inverse_frame_rotation = inverse_rotation_without_translation(frame);
    if (!start_skipped) {
        start_tilt = tilted_direction(axis_rotation(*start_axis, start_angle * 0.5f), inverse_frame_rotation, direction);
        if (start_rounded) {
            start_rounded_tilt = tilted_direction(axis_rotation(*start_axis, rounded_half_angle(start_angle)), inverse_frame_rotation, direction);
        }
    }
    auto const end_skipped = !(std::fabs(end_angle) >= MINIMUM_TILT_ANGLE) || !(std::fabs(end_angle) <= engine::radians(89.0f));
    if (!end_skipped) {
        engine::Vector3<float> const reversed = {.x = -direction.x, .y = -direction.y, .z = -direction.z};
        end_tilt = tilted_direction(axis_rotation(*end_axis, end_angle * 0.5f), inverse_frame_rotation, reversed);
        if (end_rounded) {
            end_rounded_tilt = tilted_direction(axis_rotation(*end_axis, rounded_half_angle(end_angle)), inverse_frame_rotation, reversed);
        }
    }
    level->assign_mesh(builder.mesh.get());
    engine::IntrusivePointer<engine::RefObject> main_material;
    engine::IntrusivePointer<engine::RefObject> cap_material;
    if (start_cap || end_cap) {
        cap_material = color->spine_material(table, job_state, cap_mode);
    }
    if (type == BeamType::steel_cable) {
        main_material = cable_material(table, job_state, color);
    } else {
        main_material = color->spine_material(table, job_state, cap_mode);
    }
    float twist = 0;
    float start_atan = 0;
    if (!start_skipped) {
        start_atan = std::atan2(start_tilt.x, start_tilt.y);
    }
    if (!end_skipped) {
        auto const end_atan = std::atan2(end_tilt.x, end_tilt.y);
        auto const remainder = std::fmod(end_atan - start_atan, step_angle);
        auto const wrap = remainder < 0 ? step_angle : -0.0f;
        auto sum = remainder + wrap;
        if (static_cast<double>(step_angle) * 0.5 <= static_cast<double>(sum)) {
            sum = sum - step_angle;
        }
        twist = sum;
    }
    ASSERT((step_count & 1) == 0);
    auto const ring_start_angle = start_atan + engine::radians(90.0f);
    auto const last_ring = ring_segments - 1;
    auto const radius_float = static_cast<float>(radius);
    auto const ring_setup_defaults = [](std::uint32_t flags) {
        CircleSetup setup;
        setup.flags = flags;
        setup.first_plane_normal = {.x = 0, .y = 0, .z = 1};
        setup.second_plane_normal = {.x = 0, .y = 0, .z = 1};
        setup.center_offset = {.x = 0, .y = 0};
        setup.end_angle = 0;
        setup.start_angle = 0;
        setup.texture_offset = {.x = 0, .y = 0};
        setup.texture_scale = {.x = 1, .y = 1};
        setup.texture_height_scale = 0;
        return setup;
    };
    if (last_ring >= 0) {
        auto const closed_flags = closed ? flag_closed : 0U;
        auto const piece_length = length / static_cast<double>(ring_segments);
        auto const single_short = ring_segments == 1 && piece_length < arc_length_scale;
        auto const clamped_first_v = static_cast<float>(piece_length * 0.0 / arc_length_scale);
        auto const clamped_second_v = static_cast<float>(piece_length / arc_length_scale);
        auto const first_v = single_short ? clamped_first_v : texture_repeat * 0.0f;
        auto const second_v = single_short ? clamped_second_v : texture_repeat;
        auto const texture_length = single_short ? arc_length_scale : piece_length;
        auto const height_scale = static_cast<float>(-1.0 / texture_length);
        auto const twist_double = static_cast<double>(twist);
        auto const ring_start_angle_double = static_cast<double>(ring_start_angle);
        auto const diameter_double = radius + radius;
        std::int32_t last_row = -1;
        std::int32_t row = 0;
        for (std::int32_t ring_index = 0; ring_index != ring_segments; ++ring_index) {
            auto const base_vertex = builder.vertex_count();
            float offset = 0;
            engine::Matrix4x3rm<float> ring_frame = frame;
            if (ring_index != 0) {
                offset = static_cast<float>(segment_boundary_position(ring_index, ring_segments, length, length, 0.0, length));
                ring_frame.translate_locally(0, 0, -offset);
            }
            auto const noise = engine::value_noise_lattice(rounded_lattice_coordinate(ring_frame.rows[0][3], diameter_double),
                                                          rounded_lattice_coordinate(ring_frame.rows[1][3], diameter_double),
                                                          rounded_lattice_coordinate(ring_frame.rows[2][3], diameter_double));
            auto const unit = static_cast<double>(noise) * 0.5 + 0.5;
            auto const scaled = unit * 4.0;
            auto const floored = static_cast<std::int32_t>(std::floor(scaled));
            auto const candidate_row = floored > 0 ? floored : 0;
            auto const candidate = candidate_row & 3;
            auto const next = (candidate_row + 1) & 3;
            row = candidate == last_row ? next : candidate;
            last_row = row;
            auto const first_ring_setup = [&](bool first, float ring_offset_value) {
                auto setup = ring_setup_defaults(closed_flags);
                setup.start_angle =
                    static_cast<float>(twist_double * (static_cast<double>(ring_offset_value) / length) + ring_start_angle_double);
                setup.texture_height_scale = height_scale;
                if (first) {
                    if (!start_skipped && ring_index == 0) {
                        setup.flags = closed_flags | flag_cut_by_first_plane;
                        setup.first_plane_normal = start_tilt;
                        if (start_rounded) {
                            setup.flags = closed_flags | flag_cut_by_first_plane | flag_lowered_by_second_plane;
                            setup.second_plane_normal = start_rounded_tilt;
                        }
                    }
                } else if (!end_skipped && ring_index == last_ring) {
                    setup.flags = closed_flags | flag_cut_by_first_plane;
                    setup.first_plane_normal = end_tilt;
                    if (end_rounded) {
                        setup.flags = closed_flags | flag_cut_by_first_plane | flag_raised_by_second_plane;
                        setup.second_plane_normal = end_rounded_tilt;
                    }
                }
                if (type == BeamType::steel_cable) {
                    setup.texture_scale.x = segment_hint;
                    setup.texture_offset.x = 0;
                } else if (!tinted) {
                    setup.texture_scale.x = 0.25f;
                    setup.texture_offset.x = static_cast<float>(row) * 0.25f;
                } else {
                    setup.texture_scale.x = diameter_ceiling;
                    setup.texture_offset.x = 0;
                }
                setup.texture_offset.y = first ? first_v : second_v;
                return setup;
            };
            builder.add_circle(radius_float, ring_frame, step_count, first_ring_setup(true, offset));
            engine::Matrix4x3rm<float> second_frame = frame;
            float second_offset = 0;
            if (ring_index == last_ring) {
                second_frame.rows[0][3] = end_point.x;
                second_frame.rows[1][3] = end_point.y;
                second_frame.rows[2][3] = end_point.z;
                second_offset = length_float;
            } else {
                second_offset = static_cast<float>(segment_boundary_position(ring_index + 1, ring_segments, length, length, 0.0, length));
                second_frame.translate_locally(0, 0, -second_offset);
            }
            builder.add_circle(radius_float, second_frame, step_count, first_ring_setup(false, second_offset));
            if (closed) {
                auto const second_ring_base = step_count + base_vertex;
                for (std::int32_t segment = 0; segment != step_count; ++segment) {
                    ScopedMaterialFace scoped(main_material.get());
                    auto& face = scoped.face;
                    face.vertices[0] = second_ring_base + segment + 1;
                    face.vertices[1] = base_vertex + segment;
                    face.vertices[2] = base_vertex + segment + 1;
                    builder.mesh->add_face(face);
                    face.vertices[1] = face.vertices[2];
                    face.vertices[2] = second_ring_base + segment + 2;
                    builder.mesh->add_face(face);
                }
            } else {
                auto const second_ring_base = base_vertex + step_count;
                for (std::int32_t segment = 0; segment != step_count; ++segment) {
                    ScopedMaterialFace scoped(main_material.get());
                    auto& face = scoped.face;
                    face.vertices[0] = second_ring_base + segment;
                    face.vertices[1] = base_vertex + segment;
                    auto const wrapped = (step_count - 1) == segment ? 0 : segment + 1;
                    face.vertices[2] = wrapped + base_vertex;
                    builder.mesh->add_face(face);
                    face.vertices[1] = face.vertices[2];
                    face.vertices[2] = wrapped + second_ring_base;
                    builder.mesh->add_face(face);
                }
            }
        }
        if (ring_segments >= 2) {
            auto const detail_level = terrain_triangle_cache_size();
            if (detail_level >= 1) {
                builder.mesh->apply_object_detail(detail_level, "Tube");
                builder.mesh->reorder_vertices_by_first_use();
            }
        }
    }
    if (cap_material.get() != nullptr) {
        auto const cap_setup = [&](std::uint32_t flags, float angle) {
            auto setup = ring_setup_defaults(flags);
            setup.start_angle = angle;
            return setup;
        };
        if (start_cap) {
            engine::Matrix4x3rm<float> cap_frame = frame;
            auto const cap_start = builder.vertex_count();
            auto setup = cap_setup(start_cap_flags, ring_start_angle);
            if (!start_skipped) {
                setup.flags = start_cap_cut_flags;
                setup.first_plane_normal = start_tilt;
                if (start_rounded) {
                    setup.first_plane_normal = start_rounded_tilt;
                }
            }
            builder.add_circle(radius_float, cap_frame, step_count, setup);
            builder.set_default_material(cap_material.get());
            builder.add_triangle_fan(cap_start, step_count, false);
            builder.set_default_material(nullptr);
        }
        if (end_cap) {
            engine::Matrix4x3rm<float> cap_frame = frame;
            cap_frame.rows[0][3] = end_point.x;
            cap_frame.rows[1][3] = end_point.y;
            cap_frame.rows[2][3] = end_point.z;
            auto const cap_start = builder.vertex_count();
            auto setup = cap_setup(end_cap_flags, ring_start_angle + twist);
            if (!end_skipped) {
                setup.flags = end_cap_cut_flags;
                setup.first_plane_normal = end_tilt;
                if (end_rounded) {
                    setup.first_plane_normal = end_rounded_tilt;
                }
            }
            builder.add_circle(radius_float, cap_frame, step_count, setup);
            builder.set_default_material(cap_material.get());
            builder.add_triangle_fan(cap_start, step_count, true);
            builder.set_default_material(nullptr);
        }
    }
    if (main_material.get() != nullptr) {
        level->add_reference(main_material.get());
    }
    if (cap_material.get() != nullptr) {
        level->add_reference(cap_material.get());
    }
}
}

float support_group_distance(std::uint8_t group) {
    constexpr std::array<float, 4> DISTANCES = {16900.0f, 7225.0f, 2500.0f, 2025.0f};
    auto const index = static_cast<std::uint32_t>(group) - 1U;
    if (index > 3U) {
        return FLT_MAX;
    }
    return DISTANCES[index];
}

void FinalRenderModule::build_support_tube_levels(engine::JobState* job_state, PathTable* table, std::int32_t cache_index, BeamType type,
                                                  SupportFooterColor const* color, engine::Vector3<float> const* start, engine::Vector3<float> const* end,
                                                  float diameter, float start_angle, float end_angle, bool start_cap, bool end_cap, bool lower_flag,
                                                  engine::Vector3<float> const* start_axis, bool start_rounded, engine::Vector3<float> const* end_axis,
                                                  bool end_rounded, std::uint8_t group, bool upper_flag, std::uint32_t const* layers) {
    index = cache_index;
    render_layers = *layers;
    auto const root = std::sqrt(diameter) * 25.0f;
    auto const rounding = !(root >= 0.0f) ? -0.49999988f : 0.5f;
    auto const rounded = static_cast<std::int32_t>(root + rounding);
    auto const limited = rounded < MAXIMUM_STEP_COUNT ? rounded : MAXIMUM_STEP_COUNT;
    auto const clamped = limited > MINIMUM_STEP_COUNT ? limited : MINIMUM_STEP_COUNT;
    auto const high_steps = even_step_count(static_cast<std::uint32_t>(clamped));
    auto const middle_steps = even_step_count(at_least_minimum_steps(high_steps >> 1));
    auto const low_steps = even_step_count(at_least_minimum_steps(middle_steps >> 1));
    auto const group_distance = support_group_distance(group);
    auto const lower_cap_enabled = !lower_flag;

    auto const build_level = [&](float distance, std::uint32_t steps, std::int32_t cap_mode, bool has_secondary_mesh, bool level_start_cap,
                                 bool level_end_cap, bool repeats_texture, std::int32_t level_of_detail) {
        auto const level_index = static_cast<std::int8_t>(level_count);
        level_of_detail_distances[level_index] = distance;
        build_support_tube_level(job_state, &levels[level_index], table, type, static_cast<std::int32_t>(steps), cap_mode, has_secondary_mesh, color,
                                 diameter, start_angle, end_angle, start, end, level_start_cap, level_end_cap, start_axis, start_rounded, end_axis,
                                 end_rounded, repeats_texture, level_of_detail);
        level_count = static_cast<std::int8_t>(level_count + 1);
    };

    if (type == BeamType::steel_cable) {
        auto const low_distance_limit = low_steps < middle_steps ? SECOND_DISTANCE_LIMIT : group_distance;
        auto const middle_distance_limit = middle_steps < high_steps ? FIRST_DISTANCE_LIMIT : group_distance;
        auto const first_distance = group_distance < middle_distance_limit ? group_distance : middle_distance_limit;
        build_level(first_distance, high_steps, 1, true, start_cap, end_cap, true, 0);
        if (!(middle_steps < high_steps)) {
            return;
        }
        if (middle_distance_limit < group_distance) {
            auto const middle_distance = group_distance < low_distance_limit ? group_distance : low_distance_limit;
            build_level(middle_distance, middle_steps, 1, false, lower_cap_enabled && start_cap, lower_cap_enabled && end_cap, true, 1);
        }
        if (low_steps < middle_steps && low_distance_limit < group_distance) {
            build_level(group_distance, low_steps, 1, false, lower_cap_enabled && start_cap, lower_cap_enabled && end_cap, true, 2);
        }
        return;
    }
    build_level(std::fmin(group_distance, FIRST_DISTANCE_LIMIT), high_steps, 2, true, start_cap, end_cap, upper_flag, 0);
    if (group_distance > FIRST_DISTANCE_LIMIT) {
        build_level(std::fmin(group_distance, SECOND_DISTANCE_LIMIT), middle_steps, 1, false, lower_cap_enabled && start_cap,
                    lower_cap_enabled && end_cap, upper_flag, 1);
    }
    if (group_distance > SECOND_DISTANCE_LIMIT) {
        auto const tinted = color->tinted;
        build_level(group_distance, low_steps, tinted ? 1 : 0, false, lower_cap_enabled && start_cap, lower_cap_enabled && end_cap,
                    tinted ? upper_flag : true, 2);
    }
}
}
