#include "nolimits/track_lod_mesh.hpp"

#include "engine/linear_algebra.hpp"
#include "engine/scalar_math.hpp"
#include "engine/value_noise.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/creation_mesh_builder_scope.hpp"
#include "nolimits/material_texture_path.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/track_distance.hpp"
#include "nolimits/track_lod_materials.hpp"
#include "nolimits/track_sky_light.hpp"

#include <cmath>
#include <cstdint>
#include <memory>

namespace nolimits {

namespace {

std::int32_t lattice_coordinate(float value) {
    auto const offset = !(value >= 0.0F) ? -0.49999988f : 0.5F;
    return static_cast<std::int32_t>(value + offset);
}

CircleSetup ring_setup(std::uint32_t flags) {
    CircleSetup setup;
    setup.flags = flags;
    setup.first_plane_normal = {0, 0, 1};
    setup.second_plane_normal = {0, 0, 1};
    setup.center_offset = {0, 0};
    setup.end_angle = 0;
    setup.start_angle = 0;
    setup.texture_offset = {0, 0};
    setup.texture_scale = {1, 1};
    setup.texture_height_scale = 0;
    return setup;
}

engine::Vector3<float> rotated_plane_normal(float angle) {
    engine::Matrix4x3rm<float> rotation;
    rotation.set_rotation_around_y(angle);
    engine::Vector3<float> const up = {0, 0, 1};
    engine::Vector3<float> result;
    engine::transform_point_matrix4x3rm_dispatched(rotation, up, result);
    return result;
}

}

std::unique_ptr<TrackLodMesh> build_track_lod_mesh(void* material_loader, void* material_cache, Track const* track, bool local_space,
                                       std::int32_t circle_segment_count, std::int32_t step_count, std::int32_t group_step_count,
                                       std::uint32_t color, double length, double start_position, double end_position, double first_offset,
                                       double second_offset, float radius, float width, float third_scale, WearType wear_type,
                                       std::uint8_t rail_type, TubeFlag* flags, double fourth_scale, std::int32_t repeat_count,
                                       std::int32_t level) {
    auto const flags_value = *flags;
    auto const rollbob_texture = has_flag(flags_value, TubeFlag::rollbob_rail_texture);
    auto const height_mapped_cap = rollbob_texture || has_flag(flags_value, TubeFlag::textured_with_height_map);
    auto const textured_cap = has_flag(flags_value, TubeFlag::textured);
    auto const textured = rollbob_texture || has_flag(flags_value, TubeFlag::textured_with_height_map | TubeFlag::textured);
    auto const spine_texture = textured && has_flag(flags_value, TubeFlag::spine);
    auto const rail_texture = textured && has_flag(flags_value, TubeFlag::mirrored_rail | TubeFlag::rail);
    auto const x_rail_texture =
        textured && has_flag(flags_value, TubeFlag::mirrored_four_dimensional_rail | TubeFlag::four_dimensional_rail | TubeFlag::x_rail);
    auto const closed_strip = rail_texture || spine_texture || x_rail_texture;
    auto const track_length = track->trace_length(TrackTrace::center);
    auto const* const coaster = track->coaster();
    auto* const style = coaster->style.get();
    engine::IntrusivePointer<engine::RefObject> main_material;
    engine::IntrusivePointer<engine::RefObject> cap_material;
    std::unique_ptr<TrackLodMesh> created;
    CreationMeshBuilderScope scope;
    auto& builder = scope.builder;
    auto const four_dimensional_offset = has_flag(flags_value, TubeFlag::mirrored_four_dimensional_rail | TubeFlag::four_dimensional_rail);
    auto const groups = engine::signed_divide(step_count, group_step_count);
    auto const turn_length = static_cast<double>(radius) * 25.132741228718345;
    auto const piece_length = length / static_cast<double>(groups);
    auto const ring_count = static_cast<std::int64_t>(static_cast<std::int32_t>(
        static_cast<std::uint32_t>(groups) * static_cast<std::uint32_t>(group_step_count) + static_cast<std::uint32_t>(groups)));
    std::int64_t circle_segments = circle_segment_count;
    auto const closed_bit = closed_strip ? 1 : 0;
    for (;;) {
        auto const start_cap_vertices = has_flag(flags_value, TubeFlag::start_cap) ? circle_segments : 0;
        auto const end_cap_vertices = has_flag(flags_value, TubeFlag::end_cap) ? circle_segments : 0;
        auto const total = ring_count * (circle_segments + closed_bit) + (start_cap_vertices + end_cap_vertices);
        if ((static_cast<std::uint64_t>(total) >> 16) == 0) {
            break;
        }
        --circle_segments;
    }
    auto const last_ring_index = circle_segments - 1;
    auto const segments = static_cast<std::int32_t>(circle_segments);
    if (!(segments > 2)) {
        return {};
    }
    std::uint16_t const sky_varies = track_sky_light_varies(step_count, track, track_length, length, start_position, end_position);
    if (has_flag(flags_value, TubeFlag::start_cap | TubeFlag::end_cap)) {
        if (height_mapped_cap) {
            std::uint16_t const material_flags = sky_varies;
            cap_material = cached_textured_material(material_cache, material_loader, 0, true, color, "base:data/experimental/pipecap.png", nullptr,
                                                    "base:data/experimental/pipecap-h.jpg", nullptr, nullptr, &material_flags, 1.8f);
        } else if (textured_cap) {
            std::uint16_t const material_flags = sky_varies;
            cap_material = cached_textured_material(material_cache, material_loader, 0, true, color, "base:data/experimental/pipecap.png", nullptr, nullptr,
                                                    nullptr, nullptr, &material_flags, 0.0F);
        } else {
            std::uint16_t const material_flags = sky_varies;
            cap_material = cached_colored_material(material_cache, material_loader, 0, color, &material_flags);
        }
    }
    {
        MaterialTexturePath texture;
        if (rail_texture) {
            auto chosen = rollbob_texture ? rollbob_rail_texture_path(wear_type, color) : steel_rail_texture_path(wear_type, rail_type, color);
            texture.assign(chosen);
        } else if (x_rail_texture) {
            auto chosen = steel_x_rail_texture_path(wear_type, rail_type, color);
            texture.assign(chosen);
        } else {
            auto chosen = steel_spine_texture_path(wear_type, color);
            texture.assign(chosen);
        }
        if (closed_strip) {
            if (textured) {
                std::uint16_t const material_flags = (height_mapped_cap ? (sky_varies | 8U) : sky_varies) | 0x40U;
                main_material = cached_file_material(material_cache, material_loader, nullptr, &texture,
                                                     &material_flags);
            } else {
                std::uint16_t const material_flags = sky_varies;
                main_material = cached_colored_material(material_cache, material_loader, texture.wear_index, texture.adjusted_color,
                                                        &material_flags);
            }
        } else {
            std::uint16_t const material_flags = sky_varies;
            main_material = cached_colored_material(material_cache, material_loader, texture.wear_index, texture.adjusted_color, &material_flags);
        }
    }
    auto const ring_flags_value = *flags;
    auto const strip_closing_flag = closed_strip ? 0x20U : 0U;
    auto const mirrored_flags = strip_closing_flag | 0x2U;
    auto const mirrored = has_flag(ring_flags_value, TubeFlag::mirrored_rail | TubeFlag::mirrored_four_dimensional_rail);
    auto const corner_angle =
        has_flag(ring_flags_value, TubeFlag::rail | TubeFlag::spine | TubeFlag::four_dimensional_rail | TubeFlag::x_rail) ? engine::radians(135.0f) : 0.0F;
    auto const ring_flags = mirrored ? mirrored_flags : strip_closing_flag;
    auto const start_angle = mirrored ? engine::radians(-135.0f) : corner_angle;
    auto const start_cap_flags = ring_flags | 0x100U;
    auto const third_scale_double = static_cast<double>(third_scale);
    auto const twice_radius = radius + radius;
    auto const half_turn_length = turn_length * 0.5;
    auto const group_step_count_float = static_cast<float>(group_step_count);
    auto const first_offset_float = static_cast<float>(first_offset);
    auto const second_offset_float = static_cast<float>(second_offset);
    auto const repeat_count_double = static_cast<double>(repeat_count);
    auto const repeat_from_start = has_flag(flags_value, TubeFlag::offset_ramp_at_start);
    auto const repeat_from_end = repeat_count > 0 && has_flag(flags_value, TubeFlag::offset_ramp_at_end);
    std::int32_t last_texture_row = -1;
    std::int32_t texture_row = 0;
    std::int32_t base_step = 0;
    std::int32_t remaining_steps = step_count;
    engine::Matrix4x3rm<float> frame;
    if (step_count >= 1) {
        do {
            auto const ring_start = builder.vertex_count();
            if (group_step_count >= 0) {
                std::int32_t group_step = 0;
                auto remaining = remaining_steps;
                do {
                    auto const step = base_step + group_step;
                    auto const distance = segment_boundary_position(step, step_count, track_length, length, start_position, end_position);
                    track->single_precision_frame_at_distance(TrackTrace::center, distance, !local_space, frame);
                    double lateral = 0;
                    if (four_dimensional_offset) {
                        lateral = track->lateral_offset(coaster, style, distance);
                    } else if (repeat_from_start && repeat_count >= 1 && step < repeat_count) {
                        lateral = static_cast<double>(step) / repeat_count_double * fourth_scale;
                    } else if (repeat_from_end && remaining < repeat_count) {
                        lateral = static_cast<double>(remaining) / repeat_count_double * fourth_scale;
                    } else {
                        lateral = fourth_scale;
                    }
                    builder.apply_track_sky_light(track, TrackTrace::center, distance, nullptr);
                    float texture_v = 0;
                    if (group_step == 0) {
                        engine::Vector3<float> const point = {width, static_cast<float>(lateral + third_scale_double), 0};
                        engine::Vector3<float> world;
                        engine::transform_point_matrix4x3rm_dispatched(frame, point, world);
                        auto const noise = engine::value_noise_lattice(lattice_coordinate(world.x / twice_radius),
                                                                      lattice_coordinate(world.y / twice_radius),
                                                                      lattice_coordinate(world.z / twice_radius));
                        auto const unit = static_cast<double>(noise) * 0.5 + 0.5;
                        auto const scaled = unit * 4.0;
                        auto const floored = static_cast<std::int32_t>(std::floor(scaled));
                        auto const row = floored > 0 ? floored : 0;
                        auto const candidate = row & 3;
                        auto const next = (row + 1) & 3;
                        auto const selected = candidate == last_texture_row ? next : candidate;
                        last_texture_row = selected;
                        texture_row = selected;
                    }
                    if (piece_length < half_turn_length) {
                        auto const traveled = piece_length * static_cast<double>(group_step);
                        texture_v = static_cast<float>(traveled / turn_length);
                    } else {
                        texture_v = static_cast<float>(group_step) / group_step_count_float;
                    }
                    auto setup = ring_setup(ring_flags);
                    if (first_offset != 0.0 && step == 0) {
                        setup.flags = start_cap_flags;
                        setup.first_plane_normal = rotated_plane_normal(first_offset_float);
                    }
                    if (second_offset != 0.0 && remaining_steps == group_step) {
                        setup.flags = start_cap_flags;
                        setup.first_plane_normal = rotated_plane_normal(second_offset_float);
                    }
                    setup.texture_scale.x = 0.25F;
                    setup.texture_offset.x = static_cast<float>(texture_row) * 0.25F;
                    setup.texture_offset.y = texture_v;
                    setup.start_angle = start_angle;
                    setup.center_offset.x = width;
                    setup.center_offset.y = static_cast<float>(lateral + third_scale_double);
                    builder.add_circle(radius, frame, segments, setup);
                    ++group_step;
                    --remaining;
                } while (group_step != group_step_count + 1);
                if (group_step_count >= 1) {
                    if (closed_strip) {
                        auto upper_ring = static_cast<std::int32_t>(last_ring_index) + ring_start;
                        auto lower_ring = ring_start;
                        std::int32_t pass = 0;
                        do {
                            ++pass;
                            for (std::int32_t segment = 0; segment != segments; ++segment) {
                                auto const upper = upper_ring + segment;
                                engine::StandardFace face;
                                face.material = main_material;
                                face.vertices[0] = upper + 2;
                                face.vertices[1] = lower_ring + segment;
                                face.vertices[2] = lower_ring + segment + 1;
                                builder.mesh->add_face(face);
                                face.vertices[1] = face.vertices[2];
                                face.vertices[2] = upper + 3;
                                builder.mesh->add_face(face);
                            }
                            lower_ring += segments + 1;
                            upper_ring += segments + 1;
                        } while (pass != group_step_count);
                    } else {
                        std::int32_t pass = 0;
                        do {
                            auto const lower_ring = pass * segments + ring_start;
                            ++pass;
                            auto const upper_ring = pass * segments + ring_start;
                            std::int32_t segment = 0;
                            do {
                                engine::StandardFace face;
                                face.material = main_material;
                                face.vertices[0] = segment + upper_ring;
                                face.vertices[1] = segment + lower_ring;
                                auto const following = segment + 1;
                                auto const wrapped = following == segments ? 0 : segment + 1;
                                face.vertices[2] = wrapped + lower_ring;
                                builder.mesh->add_face(face);
                                face.vertices[1] = face.vertices[2];
                                face.vertices[2] = wrapped + upper_ring;
                                builder.mesh->add_face(face);
                                segment = following;
                            } while (segment != segments);
                        } while (pass != group_step_count);
                    }
                }
            }
            remaining_steps -= group_step_count;
            base_step += group_step_count;
        } while (base_step < step_count);
    }
    if (cap_material.get() != nullptr) {
        if (has_flag(flags_value, TubeFlag::start_cap)) {
            track->single_precision_frame_at_distance(TrackTrace::center, start_position, !local_space, frame);
            double lateral = 0;
            if (four_dimensional_offset) {
                lateral = track->lateral_offset(coaster, style, start_position);
            } else if (repeat_from_start) {
                lateral = 0;
            } else {
                lateral = fourth_scale;
            }
            builder.apply_track_sky_light(track, TrackTrace::center, start_position, nullptr);
            auto const cap_start = builder.vertex_count();
            auto setup = ring_setup(0x20cU);
            if (first_offset != 0.0) {
                setup.flags = 0x30cU;
                setup.first_plane_normal = rotated_plane_normal(first_offset_float);
            }
            setup.start_angle = start_angle;
            setup.center_offset.x = width;
            setup.center_offset.y = static_cast<float>(lateral + third_scale_double);
            builder.add_circle(radius, frame, segments, setup);
            builder.set_default_material(cap_material.get());
            builder.add_triangle_fan(cap_start, segments, false);
            builder.set_default_material(nullptr);
        }
        if (has_flag(flags_value, TubeFlag::end_cap)) {
            track->single_precision_frame_at_distance(TrackTrace::center, end_position, !local_space, frame);
            double lateral = 0;
            if (four_dimensional_offset) {
                lateral = track->lateral_offset(coaster, style, end_position);
            } else if (has_flag(flags_value, TubeFlag::offset_ramp_at_end)) {
                lateral = 0;
            } else {
                lateral = fourth_scale;
            }
            builder.apply_track_sky_light(track, TrackTrace::center, end_position, nullptr);
            auto const cap_start = builder.vertex_count();
            auto setup = ring_setup(0xa04U);
            if (second_offset != 0.0) {
                setup.flags = 0xb04U;
                setup.first_plane_normal = rotated_plane_normal(second_offset_float);
            }
            setup.start_angle = start_angle;
            setup.center_offset.x = width;
            setup.center_offset.y = static_cast<float>(lateral + third_scale_double);
            builder.add_circle(radius, frame, segments, setup);
            builder.set_default_material(cap_material.get());
            builder.add_triangle_fan(cap_start, segments, true);
            builder.set_default_material(nullptr);
        }
    }
    if (step_count >= 2) {
        auto const detail_level = terrain_triangle_cache_size();
        if (detail_level >= 1) {
            builder.mesh->apply_object_detail(detail_level, "Rail");
            builder.mesh->reorder_vertices_by_first_use();
        }
    }
    if (builder.mesh != nullptr) {
        created = std::make_unique<TrackLodMesh>();
        auto* const lod_mesh = created.get();
        lod_mesh->has_secondary_mesh = has_flag(*flags, TubeFlag::secondary_mesh);
        lod_mesh->mesh = builder.mesh;
        if (main_material.get() != nullptr) {
            lod_mesh->add_reference(main_material.get());
        }
        if (cap_material.get() != nullptr) {
            lod_mesh->add_reference(cap_material.get());
        }
        lod_mesh->level = level;
    }
    return created;
}

}
