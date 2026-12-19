#include "nolimits/final_render_module.hpp"

#include "engine/allege.hpp"
#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "engine/value_noise.hpp"
#include "nolimits/cap_template.hpp"
#include "nolimits/creation_mesh_builder_scope.hpp"
#include "nolimits/material_texture_path.hpp"
#include "nolimits/support_beam_custom_material.hpp"
#include "nolimits/support_beams_build.hpp"
#include "nolimits/support_footer.hpp"
#include "nolimits/support_level_geometry.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/track_distance.hpp"
#include "nolimits/track_lod_materials.hpp"

#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace nolimits {
FinalRenderModule::FinalRenderModule() {
    reset();
}

void FinalRenderModule::reset() {
    index = -1;
    level_count = 0;
    for (std::size_t position = 0; position != FINAL_RENDER_MODULE_LEVEL_COUNT; ++position) {
        auto& level = levels[position];
        level_of_detail_distances[position] = FLT_MAX;
        level.has_secondary_mesh = false;
        level.level = 0;
        level.references.clear();
        level.mesh.reset();
        level.level = static_cast<std::int32_t>(position);
    }
    tinted = false;
    render_layers = 0;
}

bool FinalRenderModule::merge_if_equal(FinalRenderModule const* other) {
    if (other->index != index) {
        return false;
    }
    if (other->level_count != level_count) {
        return false;
    }
    if (other->render_layers != render_layers) {
        return false;
    }
    if (other->tinted != tinted) {
        return false;
    }
    auto const count = other->level_count;
    if (count < 1) {
        return true;
    }
    for (std::int32_t position = 0; position != count; ++position) {
        if (!levels[position].can_merge(&other->levels[position])) {
            return false;
        }
    }
    std::int32_t position = 0;
    do {
        levels[position].merge(&other->levels[position]);
        auto const incoming = other->level_of_detail_distances[position];
        if (level_of_detail_distances[position] < incoming) {
            level_of_detail_distances[position] = incoming;
        }
        ++position;
    } while (position < level_count);
    return true;
}

namespace {
constexpr auto MINIMUM_LENGTH_FLOAT = 0x1p-22f;

constexpr auto TIE_TEXTURE_SCALE = 0.7f;

constexpr auto CURB_TEXTURE_SCALE = 0.6f;

constexpr std::uint64_t MAXIMUM_VERTEX_COUNT = 0x2711;

std::int32_t rounded_lattice_coordinate(float scaled) {
    auto const offset = !(scaled >= 0.0f) ? -0.49999988f : 0.5f;
    return static_cast<std::int32_t>(scaled + offset);
}

engine::IntrusivePointer<engine::RefObject> texture_material(PathTable* table, engine::JobState* job_state, MaterialTexturePath& texture,
                                                     std::int32_t cap_mode) {
    if (static_cast<std::uint32_t>(cap_mode - 1) > 1U) {
        std::uint16_t const material_flags = 0;
        return cached_colored_material(table, job_state, texture.wear_index, texture.adjusted_color, &material_flags);
    }
    std::uint16_t const material_flags = cap_mode == 2 ? 8 : 0;
    return cached_file_material(table, job_state, nullptr, &texture, &material_flags);
}

engine::IntrusivePointer<engine::RefObject> curb_material(PathTable* table, engine::JobState* job_state, SupportFooterColor const* color,
                                                  std::int32_t cap_mode) {
    MaterialTexturePath texture;
    auto const swapped_flags = cap_mode == 2;
    {
        engine::FilePath text("base:experimental/pathsystem/curbs/freepbr_patchy_cement1");
        texture.path.assign_moved(text);
    }
    texture.texture_group = texture.texture_group | 3;
    texture.surface_type = 0xe;
    texture.color = static_cast<std::uint32_t>(color->color);
    std::uint16_t const material_flags = static_cast<std::uint16_t>(static_cast<std::uint32_t>(swapped_flags) << 3);
    return cached_file_material(table, job_state, nullptr, &texture, &material_flags);
}

engine::IntrusivePointer<engine::RefObject> spine_material(PathTable* table, engine::JobState* job_state, SupportFooterColor const* color,
                                                   std::int32_t cap_mode) {
    MaterialTexturePath texture;
    {
        auto chosen = color->tinted ? unpainted_tie_texture_path(color->wear_type) : steel_spine_texture_path(color->wear_type, color->color);
        texture.assign(chosen);
    }
    return texture_material(table, job_state, texture, cap_mode);
}

engine::IntrusivePointer<engine::RefObject> tie_material(PathTable* table, engine::JobState* job_state, SupportFooterColor const* color,
                                                 std::int32_t cap_mode) {
    auto texture = wooden_tie_texture_path(color->wear_type, static_cast<std::uint32_t>(color->color));
    return texture_material(table, job_state, texture, cap_mode);
}

void build_support_profile_level(engine::JobState* job_state, TrackLodMesh* level, bool has_secondary_mesh, PathTable* table, SupportProfileShape shape,
                                 std::int32_t cap_mode, SupportFooterColor const* color, engine::Vector3<float> const* start_axis, float start_angle,
                                 float end_angle, float width, float height, float thickness, float roll, float length_parameter,
                                 bool start_rounded, engine::Vector3<float> const* end_axis, bool end_rounded, engine::Vector3<float> const* start,
                                 engine::Vector3<float> const* end, bool start_cap, bool end_cap, bool absolute_roll, std::int32_t lower_detail,
                                 engine::RefObject* pick_object) {
    if (level->mesh != nullptr) {
        return;
    }
    auto const chamfered = shape >= SupportProfileShape::l_beam && shape <= SupportProfileShape::hollow && lower_detail == 0;
    level->has_secondary_mesh = has_secondary_mesh;
    auto const round_profile = shape == SupportProfileShape::wooden;
    auto const hollow_profile = shape == SupportProfileShape::hollow || shape == SupportProfileShape::rounded_hollow;
    auto const textured = round_profile || hollow_profile || color->tinted;
    auto const* const custom_material = static_cast<SupportBeamCustomMaterial const*>(pick_object);
    float template_parameter = 0;
    if (custom_material != nullptr) {
        template_parameter = custom_material->edge_width;
    }
    CapTemplate cap_template(shape, chamfered, width, height, thickness, template_parameter);
    auto const stretch = textured ? 1.0f : 4.0f;
    auto const difference = *end - *start;
    auto length_float = engine::length(difference);
    engine::Vector3<float> direction;
    if (length_float < MINIMUM_LENGTH_FLOAT) {
        length_float = 0;
    } else {
        auto const inverse_length = 1.0f / length_float;
        direction = {.x = difference.x * inverse_length, .y = difference.y * inverse_length, .z = difference.z * inverse_length};
    }
    auto const perimeter = cap_template.perimeter;
    auto const side_count = static_cast<std::int64_t>(cap_template.side_count);
    auto const length = static_cast<double>(length_float);
    if (length < 0.001) {
        return;
    }
    auto const perimeter_float = static_cast<float>(perimeter);
    auto const scale = stretch * perimeter_float;
    auto const scale_double = static_cast<double>(scale);
    auto const profile_flags = (round_profile || hollow_profile) && (custom_material == nullptr || custom_material->swaps_texture_axes)
                                   ? profile_ring_flag::SWAPPED_TEXTURE_AXES
                                   : 0U;
    CreationMeshBuilderScope scope;
    auto& builder = scope.builder;
    auto const scale_too_small = !(scale >= MINIMUM_LENGTH_FLOAT);
    std::int32_t ring_estimate = 1;
    if (!(textured || scale_too_small)) {
        auto const ring_hint = length / scale_double;
        auto const ring_offset = !(ring_hint >= 0.0) ? -0x1.ffffffffffffcp-2 : 0.5;
        auto const estimate = static_cast<std::int32_t>(ring_hint + ring_offset);
        ring_estimate = estimate > 1 ? estimate : 1;
    }
    auto const side_count_unsigned = static_cast<std::uint64_t>(side_count);
    auto vertex_total = ((static_cast<std::uint64_t>(static_cast<std::uint32_t>(ring_estimate)) << 1) + 4) * side_count_unsigned;
    std::uint64_t remaining_rings = static_cast<std::uint32_t>(ring_estimate);
    for (;;) {
        vertex_total -= side_count_unsigned << 1;
        if (vertex_total < MAXIMUM_VERTEX_COUNT) {
            break;
        }
        --remaining_rings;
        if (remaining_rings == 0) {
            return;
        }
    }
    auto const ring_count = static_cast<std::int32_t>(static_cast<std::uint32_t>(remaining_rings));
    engine::Matrix4x3rm<float> frame;
    engine::Vector3<float> local_end;
    beam_frame(*start, *end, absolute_roll, frame, local_end, roll);
    auto const start_skipped = angle_skipped(start_angle);
    engine::Vector3<float> start_tilt;
    engine::Vector3<float> end_tilt;
    auto const inverse_frame_rotation = inverse_rotation_without_translation(frame);
    if (!start_skipped) {
        start_tilt = tilted_direction(axis_rotation(*start_axis, profile_half_angle(start_angle, start_rounded)), inverse_frame_rotation, direction);
    }
    auto const end_skipped = angle_skipped(end_angle);
    if (!end_skipped) {
        engine::Vector3<float> const reversed = {.x = -direction.x, .y = -direction.y, .z = -direction.z};
        end_tilt = tilted_direction(axis_rotation(*end_axis, profile_half_angle(end_angle, end_rounded)), inverse_frame_rotation, reversed);
    }
    level->assign_mesh(builder.mesh.get());
    engine::IntrusivePointer<engine::RefObject> main_material;
    engine::IntrusivePointer<engine::RefObject> cap_material;
    float texture_scale_source = 0;
    float texture_height_source = 0;
    if (round_profile) {
        main_material = tie_material(table, job_state, color, cap_mode);
        texture_scale_source = TIE_TEXTURE_SCALE;
        texture_height_source = TIE_TEXTURE_SCALE;
    } else if (hollow_profile) {
        if (custom_material != nullptr) {
            texture_scale_source = custom_material->first_scale;
            texture_height_source = custom_material->second_scale;
            main_material = custom_material->material;
        } else {
            main_material = curb_material(table, job_state, color, cap_mode);
            texture_scale_source = CURB_TEXTURE_SCALE;
            texture_height_source = CURB_TEXTURE_SCALE;
        }
    } else {
        main_material = spine_material(table, job_state, color, cap_mode);
        texture_scale_source = TIE_TEXTURE_SCALE;
        texture_height_source = TIE_TEXTURE_SCALE;
    }
    if (start_cap || end_cap) {
        cap_material = engine::IntrusivePointer<engine::RefObject>::retained(main_material.get());
    }
    float offset_u_noise = 0;
    float offset_v_noise = 0;
    std::int32_t ring_index = 0;
    if (textured) {
        if (hollow_profile) {
            offset_v_noise = texture_height_source * length_parameter;
        } else {
            auto const middle_z = (local_end.z + frame.rows[2][3]) * 0.5f;
            auto const middle_y = (local_end.y + frame.rows[1][3]) * 0.5f;
            auto const middle_x = (local_end.x + frame.rows[0][3]) * 0.5f;
            auto const lattice_x = rounded_lattice_coordinate(middle_x * 3.0f);
            auto const lattice_y = rounded_lattice_coordinate(middle_y * 3.0f);
            auto const lattice_z = rounded_lattice_coordinate(middle_z * 3.0f);
            auto const first_noise = engine::value_noise_lattice(lattice_x, lattice_y, lattice_z);
            auto const second_noise = engine::value_noise_lattice(lattice_z, lattice_y, lattice_x);
            offset_u_noise = first_noise * 0.5f + 0.5f;
            offset_v_noise = second_noise * 0.5f + 0.5f;
        }
    }
    auto const last_ring = ring_count - 1;
    if (last_ring >= 0) {
        auto const piece_length = length / static_cast<double>(ring_count);
        auto const single_ring = ring_count == 1;
        auto const piece_shorter = piece_length < scale_double;
        auto const ring_height_a = static_cast<float>(-1.0 / piece_length);
        auto const ring_height_b = -1.0f / scale;
        auto const scale_u = texture_scale_source * perimeter_float;
        auto const zero = 0.0f;
        auto const offset_u = offset_u_noise + zero;
        auto const offset_v_double = static_cast<double>(offset_v_noise);
        auto const height_scale_textured = -texture_height_source;
        auto const clamped_first_v = static_cast<float>(piece_length * 0.0 / scale_double);
        auto const first_v_textured = static_cast<float>(static_cast<double>(texture_height_source * zero) * piece_length + offset_v_double);
        auto const clamped_second_v = static_cast<float>(piece_length / scale_double);
        auto const second_v_textured = static_cast<float>(static_cast<double>(texture_height_source) * piece_length + offset_v_double);
        auto const clamped = single_ring && piece_shorter;
        auto const ring_height = clamped ? ring_height_b : ring_height_a;
        auto const first_v_plain = clamped ? clamped_first_v : zero;
        auto const second_v_plain = clamped ? clamped_second_v : 1.0f;
        std::int32_t last_row = -1;
        std::int32_t row = 0;
        auto const make_setup = [&](bool first, bool cut, engine::Vector3<float> const& tilt) {
            ProfileRingSetup setup;
            setup.flags = profile_flags;
            setup.plane_normal = {.x = 0, .y = 0, .z = 0};
            setup.texture_scale.y = 1.0f;
            if (textured) {
                setup.texture_offset.x = offset_u;
                setup.texture_offset.y = first ? first_v_textured : second_v_textured;
                setup.texture_scale.x = scale_u;
                setup.texture_height_scale = height_scale_textured;
            } else {
                setup.texture_height_scale = ring_height;
                setup.texture_scale.x = 0.25f;
                setup.texture_offset.x = static_cast<float>(row) * 0.25f;
                setup.texture_offset.y = first ? first_v_plain : second_v_plain;
            }
            if (cut) {
                setup.flags = profile_flags | profile_ring_flag::CUT_BY_PLANE;
                setup.plane_normal = tilt;
            }
            return setup;
        };
        for (ring_index = 0; ring_index != ring_count; ++ring_index) {
            auto const base_vertex = builder.vertex_count();
            engine::Matrix4x3rm<float> ring_frame = frame;
            if (ring_index != 0) {
                auto const offset = static_cast<float>(segment_boundary_position(ring_index, ring_count, length, length, 0.0, length));
                ring_frame.translate_locally(0, 0, -offset);
            }
            auto const noise = engine::value_noise_lattice(rounded_lattice_coordinate(ring_frame.rows[0][3] / perimeter_float),
                                                          rounded_lattice_coordinate(ring_frame.rows[1][3] / perimeter_float),
                                                          rounded_lattice_coordinate(ring_frame.rows[2][3] / perimeter_float));
            auto const unit = static_cast<double>(noise) * 0.5 + 0.5;
            auto const scaled = unit * 4.0;
            auto const floored = static_cast<std::int32_t>(std::floor(scaled));
            auto const candidate_row = floored > 0 ? floored : 0;
            auto const candidate = candidate_row & 3;
            auto const next = (candidate_row + 1) & 3;
            row = candidate == last_row ? next : candidate;
            cap_template.add_ring(&builder, make_setup(true, !(start_skipped || ring_index != 0), start_tilt), ring_frame);
            engine::Matrix4x3rm<float> second_frame = frame;
            if (ring_index == last_ring) {
                second_frame.rows[0][3] = local_end.x;
                second_frame.rows[1][3] = local_end.y;
                second_frame.rows[2][3] = local_end.z;
            } else {
                auto const offset = static_cast<float>(segment_boundary_position(ring_index + 1, ring_count, length, length, 0.0, length));
                second_frame.translate_locally(0, 0, -offset);
            }
            cap_template.add_ring(&builder, make_setup(false, !(end_skipped || ring_index != last_ring), end_tilt), second_frame);
            ASSERT(builder.vertex_count() - base_vertex == cap_template.circle_vertex_count << 1);
            last_row = row;
            ScopedMaterialFace scoped(main_material.get());
            auto& face = scoped.face;
            if (side_count >= 1) {
                for (std::int64_t side = 0; side != side_count; ++side) {
                    auto const first_vertex = cap_template.side_first_vertices[static_cast<std::size_t>(side)] + base_vertex;
                    face.vertices[0] = first_vertex;
                    face.vertices[1] = first_vertex + 1;
                    face.vertices[2] = first_vertex + 1 + cap_template.circle_vertex_count;
                    builder.mesh->add_face(face);
                    face.vertices[1] = face.vertices[2];
                    face.vertices[2] = first_vertex + cap_template.circle_vertex_count;
                    builder.mesh->add_face(face);
                }
            }
        }
    }
    if (cap_material.get() != nullptr) {
        auto const cap_setup = [&](std::uint32_t flags, bool cut, engine::Vector3<float> const& tilt) {
            ProfileRingSetup setup;
            setup.flags = flags;
            setup.plane_normal = {.x = 0, .y = 0, .z = 0};
            setup.texture_height_scale = 0;
            setup.texture_scale = {.x = 1, .y = 1};
            setup.texture_offset = {.x = 0, .y = 0};
            if (cut) {
                setup.flags = flags | profile_ring_flag::CUT_BY_PLANE;
                setup.plane_normal = tilt;
            }
            return setup;
        };
        if (start_cap) {
            engine::Matrix4x3rm<float> cap_frame = frame;
            auto const setup = cap_setup(profile_ring_flag::CAP | profile_ring_flag::INVERTED_NORMALS, !start_skipped, start_tilt);
            builder.set_default_material(cap_material.get());
            cap_template.add_cap(&builder, setup, cap_frame, false);
            builder.set_default_material(nullptr);
        }
        if (end_cap) {
            engine::Matrix4x3rm<float> cap_frame = frame;
            cap_frame.rows[0][3] = local_end.x;
            cap_frame.rows[1][3] = local_end.y;
            cap_frame.rows[2][3] = local_end.z;
            auto const setup = cap_setup(profile_ring_flag::CAP, !end_skipped, end_tilt);
            builder.set_default_material(cap_material.get());
            cap_template.add_cap(&builder, setup, cap_frame, true);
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

void FinalRenderModule::build_support_profile_levels(engine::JobState* job_state, PathTable* table, std::int32_t cache_index, SupportProfileShape shape,
                                                     SupportFooterColor const* color, engine::Vector3<float> const* start_axis, bool start_rounded,
                                                     float start_angle, float end_angle, float width, float height, float thickness, float roll, float length,
                                                     engine::Vector3<float> const* end_axis, bool end_rounded, engine::Vector3<float> const* start,
                                                     engine::Vector3<float> const* end, bool start_cap, bool end_cap, bool lower_flag, bool absolute_roll,
                                                     std::uint8_t group, std::uint32_t const* layers, engine::RefObject* pick_object) {
    index = cache_index;
    render_layers = *layers;
    build_support_profile_level(job_state, &levels[0], true, table, shape, 2, color, start_axis, start_angle, end_angle, width, height,
                                thickness, roll, length, start_rounded, end_axis, end_rounded, start, end, start_cap, end_cap, absolute_roll, 0,
                                pick_object);
    level_count = 1;
    if (shape == SupportProfileShape::rounded_hollow || shape == SupportProfileShape::hollow) {
        level_of_detail_distances[0] = 22500.0f;
        return;
    }
    level_of_detail_distances[0] = 225.0f;
    level_of_detail_distances[1] = support_group_distance(group);
    auto const lower_cap_enabled = !lower_flag;
    build_support_profile_level(job_state, &levels[1], false, table, shape, 1, color, start_axis, start_angle, end_angle, width, height,
                                thickness, roll, length, start_rounded, end_axis, end_rounded, start, end, lower_cap_enabled && start_cap,
                                lower_cap_enabled && end_cap, absolute_roll, 1, pick_object);
    level_count = 2;
}

std::uint32_t FinalRenderModule::even_step_count(std::uint32_t count) {
    return (count & 1U) + count;
}

std::uint32_t FinalRenderModule::at_least_minimum_steps(std::uint32_t count) {
    return count > 4U ? count : 4U;
}
}
