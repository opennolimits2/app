#include "nolimits/edit_object_draw.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/color.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/inverse_square_root.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/material.hpp"
#include "engine/render_target_attachment_bit.hpp"
#include "engine/renderer.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/vertex.hpp"
#include "nolimits/edit_object_draw_points.hpp"
#include "nolimits/main_render_view.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {

struct EditObjectLitVertex {
    engine::Vector3<float> position;
    engine::Vector3<float> normal;
    float diffuse_dot = 0;
    float specular_dot = 0;
    float cached_power = 0;
    std::uint8_t cached_exponent = 0;
    std::uint8_t specular_dot_valid = 0;
};

namespace {

struct MaterialLighting {
    float base_red = 0;
    float diffuse_red = 0;
    engine::Vector2<float> base_blue_green;
    engine::Vector2<float> diffuse_blue_green;
    float specular_red = 0;
    engine::Vector2<float> specular_blue_green;
    bool specular_active = false;
};

float channel_fraction(std::uint32_t channels, std::uint32_t shift) {
    return static_cast<float>((channels >> shift) & 0xff) / 255.0f;
}

MaterialLighting material_lighting(EditObjectDrawState const* state, engine::Material const* material) {
    auto const material_color = material->color;
    auto const ambient = state->light_colors[2];
    auto const diffuse = state->light_colors[0];
    auto const specular = state->light_colors[1];
    auto const specular_color = material->specular_color();
    auto const material_red = channel_fraction(material_color, 0);
    auto const material_green = channel_fraction(material_color, 8);
    auto const material_blue = channel_fraction(material_color, 16);
    MaterialLighting lighting;
    lighting.base_red = material_red * channel_fraction(ambient, 0);
    lighting.diffuse_red = material_red * channel_fraction(diffuse, 0);
    lighting.base_blue_green = {.x = channel_fraction(ambient, 16) * material_blue, .y = material_green * channel_fraction(ambient, 8)};
    lighting.diffuse_blue_green = {.x = material_blue * channel_fraction(diffuse, 16), .y = material_green * channel_fraction(diffuse, 8)};
    lighting.specular_red = channel_fraction(specular_color, 0) * channel_fraction(specular, 0);
    lighting.specular_blue_green = {.x = channel_fraction(specular_color, 16) * channel_fraction(specular, 16),
                                    .y = channel_fraction(specular_color, 8) * channel_fraction(specular, 8)};
    lighting.specular_active = lighting.specular_red != 0.0f || lighting.specular_blue_green.y != 0.0f || lighting.specular_blue_green.x != 0.0f;
    return lighting;
}

float integer_power(float base, std::int32_t exponent) {
    if (exponent == 0) {
        return 1.0f;
    }
    auto result = base;
    auto power = exponent;
    if (exponent != 1) {
        power = 2;
        do {
            result = result * result;
            power = power << 1;
        } while (power <= exponent);
        power = power >> 1;
    }
    if (power < exponent) {
        auto remaining = exponent - power;
        do {
            result = base * result;
            --remaining;
        } while (remaining != 0);
    }
    return result;
}

engine::Vector3<float> normalized_light_direction(EditObjectDrawState const* state) {
    auto const x = state->light_direction[0];
    auto const y = state->light_direction[1];
    auto const z = state->light_direction[2];
    auto length = y * y;
    length = x * x + length;
    length = z * z + length;
    length = std::sqrt(length);
    if (length < 0x1p-22f) {
        return {};
    }
    auto const reciprocal = 1.0f / length;
    return {.x = x * reciprocal, .y = y * reciprocal, .z = z * reciprocal};
}

float light_dot(engine::Vector3<float> const& light, engine::Vector3<float> const& normal) {
    auto dot = light.y * normal.y;
    dot = light.x * normal.x + dot;
    dot = light.z * normal.z + dot;
    return dot;
}

float compute_specular_dot(engine::ViewState const& view_state, engine::Vector3<float> const& light, EditObjectLitVertex const& vertex) {
    auto x = view_state.camera_position.x - vertex.position.x;
    auto y = view_state.camera_position.y - vertex.position.y;
    auto z = view_state.camera_position.z - vertex.position.z;
    auto length_squared = y * y;
    length_squared = x * x + length_squared;
    length_squared = z * z + length_squared;
    auto const first_scale = engine::fast_inverse_square_root(length_squared);
    x = x * first_scale;
    y = y * first_scale;
    z = z * first_scale;
    x = light.x + x;
    y = light.y + y;
    z = light.z + z;
    length_squared = y * y;
    length_squared = x * x + length_squared;
    length_squared = z * z + length_squared;
    auto const second_scale = engine::fast_inverse_square_root(length_squared);
    x = x * second_scale;
    y = y * second_scale;
    z = z * second_scale;
    auto dot = vertex.normal.y * y;
    dot = x * vertex.normal.x + dot;
    dot = z * vertex.normal.z + dot;
    return dot;
}
}

bool EditObjectDrawView::group_faces_away(EditObjectLitVertex const* buffer, engine::StandardFace const* record) {
    auto const& first = buffer[record->vertices[0]].position;
    auto const edge_a = buffer[record->vertices[2]].position - first;
    auto const edge_b = buffer[record->vertices[1]].position - first;
    engine::Vector3<float> normal;
    engine::cross_dispatched(edge_a, edge_b, normal);
    if (!normal_matrix_computed) {
        normal_matrix_computed = true;
        view_state.view.normal_matrix_into(normal_matrix);
    }
    auto const& row = normal_matrix.rows[2];
    auto facing = row[1] * normal.y;
    facing = row[0] * normal.x + facing;
    facing = row[2] * normal.z + facing;
    facing = facing + row[3];
    return facing > 0.0f;
}

void EditObjectDrawObject::fill_uniform_vertices(EditObjectDrawState const* state, float scale, engine::Vector3<float> const& light,
                                                 EditObjectMeshEntry const* entry, engine::StandardMesh const* mesh, std::int32_t vertex_count,
                                                 EditObjectLitVertex* buffer) {
    auto const& rows = entry->frame.rows;
    auto const uniform_scale = rows[0][0];
    for (std::int32_t index = 0; index != vertex_count; ++index) {
        auto const& source = mesh->vertices[index];
        engine::Vector3<float> point;
        auto const scaled_x = source.position.x * uniform_scale;
        auto const scaled_y = source.position.y * uniform_scale;
        auto const scaled_z = uniform_scale * source.position.z;
        point.x = rows[0][3] + scaled_x;
        point.y = rows[1][3] + scaled_y;
        point.z = rows[2][3] + scaled_z;
        auto& destination = buffer[index];
        destination.position = vertex_point(this, state, point, scale);
        destination.normal = source.normal;
        destination.diffuse_dot = light_dot(light, destination.normal);
        destination.cached_power = 0;
        destination.cached_exponent = UINT8_MAX;
        destination.specular_dot_valid = 0;
    }
}

void EditObjectDrawObject::fill_general_vertices(EditObjectDrawState const* state, float scale, engine::Vector3<float> const& light,
                                                 EditObjectMeshEntry const* entry, engine::StandardMesh const* mesh, std::int32_t vertex_count,
                                                 EditObjectLitVertex* buffer) {
    engine::Matrix4x3rm<float> normal_matrix;
    entry->frame.normal_matrix_into(normal_matrix);
    for (std::int32_t index = 0; index != vertex_count; ++index) {
        auto const& source = mesh->vertices[index];
        engine::Vector3<float> point;
        engine::transform_point_matrix4x3rm_dispatched(entry->frame, source.position, point);
        auto& destination = buffer[index];
        destination.position = vertex_point(this, state, point, scale);
        auto const rotated = normal_matrix.rotate_vector(source.normal);
        auto length_squared = rotated.y * rotated.y;
        length_squared = rotated.x * rotated.x + length_squared;
        length_squared = rotated.z * rotated.z + length_squared;
        auto const normal_scale = engine::fast_inverse_square_root(length_squared);
        destination.normal = {.x = rotated.x * normal_scale, .y = rotated.y * normal_scale, .z = rotated.z * normal_scale};
        destination.diffuse_dot = light_dot(light, destination.normal);
        destination.cached_power = 0;
        destination.cached_exponent = UINT8_MAX;
        destination.specular_dot_valid = 0;
    }
}

void EditObjectDrawObject::draw_meshes(engine::DynamicDraw* draw, EditObjectDrawView* view) {
    auto const layer_filter = view->render_layer_filter;
    auto const variant_filter = view->variant_filter;
    auto const usage = engine::frame_buffer_usage(engine::render_target_attachment_bits);
    auto const depth_pass = usage == engine::FrameBufferUsage::shadow_map || usage == engine::FrameBufferUsage::linear_depth;
    EditObjectLitVertex* vertex_buffer = nullptr;
    std::uint32_t vertex_capacity = 0;
    auto* entry = mesh_entries.data();
    auto* const end = entry + mesh_entries.size();
    if (entry == end) {
        return;
    }
    EditObjectDrawState const* state = nullptr;
    std::int32_t previous_index = -1;
    auto scale = 1.0f;
    engine::Vector3<float> light;
    engine::Material const* current_material = nullptr;
    MaterialLighting lighting;
    auto began = false;
    for (; entry != end; ++entry) {
        if ((entry->render_layers & layer_filter) == 0) {
            continue;
        }
        if ((entry->variant_mask & variant_filter) == 0) {
            continue;
        }
        if (!entry_is_visible(view, entry)) {
            continue;
        }
        auto const index = entry->draw_state_index;
        if (index == previous_index) {
            if (state == nullptr) {
                continue;
            }
        } else {
            state = draw_state_at(this, index);
            scale = state->scale_for(view);
            light = normalized_light_direction(state);
        }
        previous_index = index;
        auto* const mesh = view->select_level_of_detail(entry);
        if (mesh == nullptr) {
            continue;
        }
        auto* const container = mesh->node_container();
        auto const group_count = container->face_count();
        if (group_count == 0) {
            continue;
        }
        auto const vertex_count = mesh->get_vertex_count();
        if (static_cast<std::uint32_t>(vertex_count) > vertex_capacity) {
            if (vertex_buffer != nullptr) {
                engine::free_aligned_memory(vertex_buffer);
                vertex_buffer = nullptr;
            }
            vertex_buffer = static_cast<EditObjectLitVertex*>(
                engine::allocate_aligned_memory(static_cast<std::size_t>(static_cast<std::int64_t>(vertex_count) * sizeof(EditObjectLitVertex))));
            vertex_capacity = static_cast<std::uint32_t>(vertex_count);
        }
        auto const& frame_rows = entry->frame.rows;
        auto const uniform_scale = frame_rows[0][0] == frame_rows[1][1] && frame_rows[0][1] == 0.0f && frame_rows[0][2] == 0.0f &&
                                   frame_rows[1][0] == 0.0f && frame_rows[0][0] == frame_rows[2][2] && frame_rows[1][2] == 0.0f &&
                                   frame_rows[2][0] == 0.0f && frame_rows[2][1] == 0.0f;
        if (uniform_scale) {
            fill_uniform_vertices(state, scale, light, entry, mesh, vertex_count, vertex_buffer);
        } else {
            fill_general_vertices(state, scale, light, entry, mesh, vertex_count, vertex_buffer);
        }
        if (group_count < 1) {
            continue;
        }
        for (std::int32_t group = 0; group != group_count; ++group) {
            auto* const current_container = mesh->node_container();
            auto* const record = current_container->face(group);
            auto* const material = static_cast<engine::Material const*>(record->material.get());
            if (material == nullptr) {
                continue;
            }
            if (has_flag(view->view_state.flags, engine::ViewStateFlag::orthographic) && view->group_faces_away(vertex_buffer, record)) {
                continue;
            }
            if (depth_pass) {
                if (!began) {
                    draw->begin_primitives(engine::DynamicPrimitiveType::triangles);
                }
                auto* const vertices = reinterpret_cast<engine::ColoredVertex*>(draw->advance_primitive());
                for (std::size_t corner = 0; corner != 3; ++corner) {
                    vertices[corner] = {.position = vertex_buffer[record->vertices[corner]].position, .color = 0};
                }
                began = true;
                current_material = material;
                continue;
            }
            if (material != current_material) {
                lighting = material_lighting(state, material);
                current_material = material;
            }
            if (!began) {
                draw->begin_primitives(engine::DynamicPrimitiveType::triangles);
            }
            auto* const vertices = reinterpret_cast<engine::ColoredVertex*>(draw->advance_primitive());
            for (std::size_t corner = 0; corner != 3; ++corner) {
                auto& vertex = vertex_buffer[record->vertices[corner]];
                auto const dot = vertex.diffuse_dot;
                auto red = lighting.base_red;
                auto blue_green = lighting.base_blue_green;
                if (dot > 0.0f) {
                    auto const red_term = lighting.diffuse_red * dot;
                    red = lighting.base_red + red_term;
                    auto const blue_term = lighting.diffuse_blue_green.x * dot;
                    auto const green_term = lighting.diffuse_blue_green.y * dot;
                    blue_green = {.x = lighting.base_blue_green.x + blue_term, .y = lighting.base_blue_green.y + green_term};
                    if (lighting.specular_active) {
                        if (vertex.specular_dot_valid == 0) {
                            vertex.specular_dot = compute_specular_dot(view->view_state, light, vertex);
                            vertex.specular_dot_valid = 1;
                        }
                        auto const shininess = current_material->shininess();
                        if (vertex.specular_dot <= 0.0f) {
                            if (shininess == 0) {
                                red = lighting.specular_red + red;
                                blue_green = {.x = lighting.specular_blue_green.x + blue_green.x, .y = lighting.specular_blue_green.y + blue_green.y};
                            }
                        } else {
                            float power;
                            if (shininess != static_cast<std::int32_t>(vertex.cached_exponent)) {
                                power = integer_power(vertex.specular_dot, shininess);
                                vertex.cached_power = power;
                                vertex.cached_exponent = static_cast<std::uint8_t>(shininess);
                            } else {
                                power = vertex.cached_power;
                            }
                            auto const specular_red_term = lighting.specular_red * power;
                            auto const specular_blue_term = lighting.specular_blue_green.x * power;
                            auto const specular_green_term = lighting.specular_blue_green.y * power;
                            red = red + specular_red_term;
                            blue_green = {.x = blue_green.x + specular_blue_term, .y = blue_green.y + specular_green_term};
                        }
                    }
                }
                engine::PackedColor color;
                color.set_red_fraction(red);
                color.set_green_fraction(blue_green.y);
                color.set_blue_fraction(blue_green.x);
                color.set_alpha(0xff);
                vertices[corner] = {.position = vertex.position, .color = color.channels};
            }
            began = true;
        }
    }
    if (began) {
        draw->end_primitives();
    }
    if (vertex_buffer != nullptr) {
        engine::free_aligned_memory(vertex_buffer);
    }
}
}
