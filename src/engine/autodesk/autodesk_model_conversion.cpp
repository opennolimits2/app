#include "engine/allege.hpp"
#include "engine/angle.hpp"
#include "engine/autodesk/autodesk_model.hpp"
#include "engine/autodesk/vertex_3ds.hpp"
#include "engine/color.hpp"
#include "engine/converted_triangle.hpp"
#include "engine/corner_indices.hpp"
#include "engine/exact_vector2_order.hpp"
#include "engine/exact_vector3_order.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/light.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/material.hpp"
#include "engine/mesh_conversion.hpp"
#include "engine/model.hpp"
#include "engine/node.hpp"
#include "engine/node_owner.hpp"
#include "engine/scene_model.hpp"
#include "engine/scene_model_loading.hpp"
#include "engine/smoothing_group_normal.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/tolerance_vector3_order.hpp"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace engine {
namespace {
constexpr float MINIMUM_AXIS_LENGTH = 0x1p-22f;
constexpr double DEFAULT_FRAME_RATE = 30.0;
constexpr std::size_t MAXIMUM_VALUE_COUNT = 0x7ffffffd;
constexpr std::size_t POSITION_ROW = 0;
constexpr std::size_t UV_ROW = 1;
constexpr std::size_t NORMAL_ROW = 3;
constexpr std::int32_t UNASSIGNED_CORNER_INDEX = -1;

}

void autodesk::Node_3DS::convert_rotation_keys(Node* target, double frame_rate) const {
    auto const count = rotation_keys.size();
    ASSERT(count < std::size_t(INT32_MAX));

    target->resize_rotation_keys(static_cast<std::int32_t>(count), true);
    if (rotation_keys.empty()) {
        return;
    }
    for (std::size_t index = 0; index < count; ++index) {
        auto const& key = rotation_keys[index];
        target->flags |= NodeFlag::rotation_keys_invalid;
        auto& frame = target->rotation_keys[index];
        frame.time = key_time(key.frame, frame_rate);
        auto const x = key.axis.x;
        auto const y = key.axis.y;
        auto const z = key.axis.z;
        auto const squared_length = z * z + (x * x + y * y);
        if (squared_length >= FLT_MIN) {
            Vector3<float> axis = key.axis;
            auto const length = std::sqrt(axis.z * axis.z + (axis.x * axis.x + axis.y * axis.y));
            if (!(length < MINIMUM_AXIS_LENGTH)) {
                auto const inverse = 1.0f / length;
                axis.x = axis.x * inverse;
                axis.y = axis.y * inverse;
                axis.z = axis.z * inverse;
            } else {
                axis.x = 0;
                axis.y = 0;
                axis.z = 0;
            }
            auto const angle = static_cast<float>(wrap_radians(static_cast<double>(-key.angle), true));
            auto const flipped = -axis.y;
            axis.y = axis.z;
            axis.z = flipped;
            frame.key.set(angle, axis);
        } else {
            Vector3<float> const axis = {.x = 1.0f, .y = 0, .z = 0};
            frame.key.set(0.0f, axis);
        }
        frame.tension = key.spline.tension;
        frame.continuity = key.spline.continuity;
        frame.bias = key.spline.bias;
    }
}

IntrusivePointer<Model> autodesk::Model_3DS::convert(FilePath const& directory, SceneLoadOptions* options) {
    std::map<autodesk::Material_3DS const*, IntrusivePointer<Material>> converted_materials;
    std::map<autodesk::Node_3DS const*, IntrusivePointer<Node>> nodes;
    auto scale = 1.0f;
    if (!options->autodesk_ignore_transforms && options->second) {
        scale = static_cast<float>(static_cast<double>(master_scale) * 0.0254);
    }
    auto const back_side_normal_factor = options->mark_back_sides && !options->lightwave_option ? -0.25f : -1.0f;
    auto* const converted = new Model();
    IntrusivePointer<Model> result{converted};
    converted->frame_rate = DEFAULT_FRAME_RATE;
    converted->source_path.assign(directory);
    PackedColor ambient;
    ambient.set_red_fraction(ambient_light.x);
    ambient.set_green_fraction(ambient_light.y);
    ambient.set_blue_fraction(ambient_light.z);
    ambient.set_alpha_fraction(1.0f);
    converted->ambient_color = ambient.channels;
    for (auto const& light_source : lights) {
        auto* const source = light_source.get();
        auto node = create_node();
        auto light = make_default_light();
        auto const position = converted_vector(source->position, scale);
        node->set_name_text(source->name.c_str());
        if (source->spotlight) {
            auto const target = converted_vector(source->spot_target, scale);
            auto const offset = target - position;
            Vector3<float> const up = {.x = 0, .y = 0, .z = 0};
            auto const length = std::sqrt(offset.z * offset.z + (offset.x * offset.x + offset.y * offset.y));
            Vector3<float> direction;
            if (!(length < MINIMUM_AXIS_LENGTH)) {
                auto const inverse = 1.0f / length;
                direction = {.x = offset.x * inverse, .y = offset.y * inverse, .z = offset.z * inverse};
            } else {
                direction = {.x = 0, .y = 0, .z = 0};
            }
            auto const cone_half_angle = source->falloff * 0.5f;
            auto const hotspot_half_angle = source->hotspot * 0.5f;
            auto const exponent = spot_exponent(cone_half_angle, hotspot_half_angle);
            auto const range = source->attenuated ? scale * source->outer_range : std::numeric_limits<float>::max();
            light->set_spot(position, cone_half_angle, exponent, range, direction, up);
        } else {
            auto const range = source->attenuated ? scale * source->outer_range : std::numeric_limits<float>::max();
            light->set_point(position, range);
        }
        PackedColor diffuse;
        diffuse.set_red_fraction(source->color.x);
        diffuse.set_green_fraction(source->color.y);
        diffuse.set_blue_fraction(source->color.z);
        diffuse.set_alpha_fraction(1.0f);
        light->set_diffuse_color(diffuse.channels);
        light->directional = source->enabled;
        light->color_scale = source->multiplier;
        {
            auto handed = std::move(light);
            node->set_light(handed);
        }
        converted->add_node(node.get());
        source->convert_position_keys(node.get(), DEFAULT_FRAME_RATE, scale);
        source->convert_rotation_keys(node.get(), DEFAULT_FRAME_RATE);
        source->convert_scale_keys(node.get(), DEFAULT_FRAME_RATE);
        nodes.emplace(source, std::move(node));
    }
    for (auto const& camera_source : cameras) {
        auto* const source = camera_source.get();
        auto node = create_node();
        auto camera_transform = create_camera_transform();
        node->set_name(source->name);
        auto const position = converted_vector(*source->position_pointer(), scale);
        auto const target = converted_vector(*source->target_pointer(), scale);
        auto const offset_x = target.x - position.x;
        auto const offset_y = target.y - position.y;
        auto const offset_z = target.z - position.z;
        auto const squared_length = offset_z * offset_z + (offset_x * offset_x + offset_y * offset_y);
        auto const fallback_y = !options->y_up ? -1.0f : 0.0f;
        auto const fallback_z = !options->y_up ? 0.0f : -1.0f;
        auto const direction_x = squared_length < FLT_MIN ? 0.0f : offset_x;
        auto const direction_y = squared_length < FLT_MIN ? fallback_y : offset_y;
        auto const direction_z = squared_length < FLT_MIN ? fallback_z : offset_z;
        auto const pitch = std::atan2(direction_y, std::sqrt(direction_x * direction_x + direction_z * direction_z));
        auto matrix = Matrix4x3rm<float>::identity();
        matrix.translate_locally(position.x, position.y, position.z);
        auto const yaw = std::atan2(-direction_x, -direction_z);
        matrix.rotate_locally_around_y(yaw);
        matrix.rotate_locally_around_x(pitch);
        *camera_transform = matrix;
        converted->add_node(node.get());
        source->convert_position_keys(node.get(), DEFAULT_FRAME_RATE, scale);
        source->convert_rotation_keys(node.get(), DEFAULT_FRAME_RATE);
        source->convert_scale_keys(node.get(), DEFAULT_FRAME_RATE);
        {
            auto handed = std::move(camera_transform);
            node->set_camera_transform(handed);
        }
        nodes.emplace(source, std::move(node));
    }
    if (options->first && !options->autodesk_ignore_transforms) {
        for (auto const& dummy_source : dummies) {
            auto* const source = dummy_source.get();
            auto node = create_node();
            node->set_name(source->name);
            source->convert_position_keys(node.get(), DEFAULT_FRAME_RATE, scale);
            source->convert_rotation_keys(node.get(), DEFAULT_FRAME_RATE);
            source->convert_scale_keys(node.get(), DEFAULT_FRAME_RATE);
            converted->add_node(node.get());
            nodes.emplace(source, std::move(node));
        }
    }
    auto const source_mesh_total = mesh_count();
    for (std::int32_t mesh_index = 0; mesh_index < source_mesh_total; ++mesh_index) {
        auto* const source = mesh(mesh_index);
        auto mesh = create_standard_mesh();
        mesh->set_name(source->name);
        converted->add_mesh(mesh.get());
    }
    for (auto const& instance_source : instances) {
        auto* const instance = instance_source.get();
        auto* const instance_mesh = instance->mesh;
        auto const mesh_total = mesh_count();
        for (std::int32_t mesh_index = 0; mesh_index < mesh_total; ++mesh_index) {
            if (mesh(mesh_index) != instance_mesh) {
                continue;
            }
            auto mesh = converted->mesh_reference(mesh_index);
            if (mesh.get() == nullptr) {
                break;
            }
            auto node = create_node();
            {
                auto owner = create_node_owner();
                owner->set_mesh(mesh.get());
                auto handed = std::move(owner);
                node->set_owner(handed);
            }
            node->set_name(instance_mesh->name);
            if (!options->autodesk_ignore_transforms) {
                node->set_pivot(converted_vector(instance->pivot, scale));
                if (options->first) {
                    instance->convert_position_keys(node.get(), DEFAULT_FRAME_RATE, scale);
                    instance->convert_rotation_keys(node.get(), DEFAULT_FRAME_RATE);
                    instance->convert_scale_keys(node.get(), DEFAULT_FRAME_RATE);
                }
            }
            converted->add_node(node.get());
            nodes.emplace(instance, std::move(node));
            break;
        }
    }
    auto const converted_mesh_total = static_cast<std::int32_t>(converted->mesh_count());
    for (std::int32_t mesh_index = 0; mesh_index < converted_mesh_total; ++mesh_index) {
        auto* const mesh = converted->mesh_at(mesh_index);
        auto owned = false;
        for (auto const& node : converted->nodes) {
            auto* const owner = node->owner.get();
            if (owner != nullptr && owner->mesh.get() == mesh) {
                owned = true;
                break;
            }
        }
        if (owned) {
            continue;
        }
        converted->create_mesh_node(mesh);
    }
    for (auto const& [source, node] : nodes) {
        auto const* const parent = source->parent;
        if (parent == nullptr) {
            continue;
        }
        auto const found = nodes.find(parent);
        if (found == nodes.end()) {
            continue;
        }
        node->set_parent(found->second.get());
    }
    {
        auto material = Material::create();
        material->reset();
        converted_materials.emplace(static_cast<autodesk::Material_3DS const*>(nullptr), IntrusivePointer<Material>::retained(material.get()));
        converted->add_material(material.get(), true);
    }
    auto any_two_sided = false;
    for (auto const& source : materials) {
        if (source != nullptr) {
            any_two_sided = source->two_sided || any_two_sided;
        }
        auto material = source->convert_material(options->lightwave_option);
        converted->add_material(material.get(), true);
        converted_materials.emplace(source.get(), std::move(material));
    }
    Vector3Indices positions(MAXIMUM_VALUE_COUNT);
    Vector2Indices uvs(MAXIMUM_VALUE_COUNT);
    NormalIndices normals(MAXIMUM_VALUE_COUNT);
    std::vector<std::vector<SmoothingGroupNormal>> per_vertex;
    std::vector<ConvertedTriangle> front_triangles;
    std::vector<ConvertedTriangle> back_triangles;
    std::uint64_t maximum_faces = 0;
    std::uint64_t maximum_vertices = 0;
    for (std::int32_t mesh_index = 0; mesh_index < source_mesh_total; ++mesh_index) {
        auto const* const source = mesh(mesh_index);
        auto const vertex_count = static_cast<std::uint64_t>(static_cast<std::int64_t>(source->vertex_count));
        auto const face_count = static_cast<std::uint64_t>(static_cast<std::int64_t>(source->face_count));
        maximum_faces = maximum_faces > face_count ? maximum_faces : face_count;
        maximum_vertices = maximum_vertices > vertex_count ? maximum_vertices : vertex_count;
    }
    front_triangles.reserve(maximum_faces);
    if (any_two_sided) {
        back_triangles.reserve(maximum_faces);
    }
    positions.reserve(maximum_vertices);
    uvs.reserve(maximum_vertices);
    for (std::int32_t mesh_index = 0; mesh_index < source_mesh_total; ++mesh_index) {
        Vector3Indices::clear(&positions);
        Vector2Indices::clear(&uvs);
        NormalIndices::clear(&normals);
        front_triangles.clear();
        back_triangles.clear();
        CornerIndices corner_lookup;
        auto* const standard = converted->mesh_at(mesh_index)->as_standard_mesh();
        ASSERT(standard != nullptr);
        auto const* const source = mesh(mesh_index);
        auto const mesh = IntrusivePointer<StandardMesh>::retained(standard);
        per_vertex.resize(static_cast<std::size_t>(static_cast<std::int64_t>(source->vertex_count)));
        for (auto& entries : per_vertex) {
            entries.clear();
        }
        auto mirrored = false;
        auto matrix = Matrix4x4<float>::identity();
        auto inverse = Matrix4x4<float>::identity();
        if (!options->autodesk_ignore_transforms) {
            matrix = source->matrix;
            Matrix4x4<float> inverted;
            invert_matrix4x4_dispatched(matrix, inverted);
            inverse = inverted;
            mirrored = source->mirrored;
        }
        auto const face_count = source->face_count >= 1 ? static_cast<std::uint64_t>(static_cast<std::uint32_t>(source->face_count)) : 0;
        for (std::uint64_t face_index = 0; face_index != face_count; ++face_index) {
            auto const& face = source->faces[face_index];
            auto first = source->vertices[face.vertex_indices[0]].sample_corner(inverse);
            auto second = source->vertices[face.vertex_indices[1]].sample_corner(inverse);
            auto third = source->vertices[face.vertex_indices[2]].sample_corner(inverse);
            if (mirrored) {
                first.position.x = -first.position.x;
                second.position.x = -second.position.x;
                third.position.x = -third.position.x;
                std::swap(first, third);
            }
            if (!options->first) {
                first.position = transformed_point(matrix, first.position);
                second.position = transformed_point(matrix, second.position);
                third.position = transformed_point(matrix, third.position);
            }
            first.position = converted_vector(first.position, scale);
            second.position = converted_vector(second.position, scale);
            third.position = converted_vector(third.position, scale);
            Vector3<float> unit_normal;
            Vector3<float> normal;
            if (!triangle_normal(first.position, second.position, third.position, unit_normal, normal)) {
                continue;
            }
            ConvertedTriangle triangle;
            triangle.corner_indices[POSITION_ROW][0] = static_cast<std::int32_t>(positions.index_or_add(first.position));
            triangle.corner_indices[UV_ROW][0] = static_cast<std::int32_t>(uvs.index_or_add(first.texture_coordinate));
            triangle.corner_indices[2][0] = UNASSIGNED_CORNER_INDEX;
            triangle.corner_indices[4][0] = UNASSIGNED_CORNER_INDEX;
            triangle.corner_indices[NORMAL_ROW][0] = UNASSIGNED_CORNER_INDEX;
            triangle.corner_indices[POSITION_ROW][1] = static_cast<std::int32_t>(positions.index_or_add(second.position));
            triangle.corner_indices[UV_ROW][1] = static_cast<std::int32_t>(uvs.index_or_add(second.texture_coordinate));
            triangle.corner_indices[2][1] = UNASSIGNED_CORNER_INDEX;
            triangle.corner_indices[4][1] = UNASSIGNED_CORNER_INDEX;
            triangle.corner_indices[NORMAL_ROW][1] = UNASSIGNED_CORNER_INDEX;
            triangle.corner_indices[POSITION_ROW][2] = static_cast<std::int32_t>(positions.index_or_add(third.position));
            triangle.corner_indices[UV_ROW][2] = static_cast<std::int32_t>(uvs.index_or_add(third.texture_coordinate));
            triangle.corner_indices[2][2] = UNASSIGNED_CORNER_INDEX;
            triangle.corner_indices[4][2] = UNASSIGNED_CORNER_INDEX;
            triangle.corner_indices[NORMAL_ROW][2] = UNASSIGNED_CORNER_INDEX;
            auto const found = converted_materials.find(face.material);
            if (found == converted_materials.end()) {
                triangle.set_material(nullptr);
                ASSERT(false);
            }
            triangle.set_material(found->second.get());
            auto const back_face = !options->lightwave_option && face.material != nullptr && face.material->two_sided;
            triangle.smoothing_group = face.smoothing_group;
            triangle.reversed = false;
            if (face.smoothing_group == 0) {
                auto const index = static_cast<std::int32_t>(normals.index_or_add(unit_normal));
                triangle.corner_indices[NORMAL_ROW] = {index, index, index};
            } else {
                triangle.corner_indices[NORMAL_ROW][0] = mirrored ? face.vertex_indices[2] : face.vertex_indices[0];
                SmoothingGroupNormal::add(per_vertex[face.vertex_indices[mirrored ? 2 : 0]], face.smoothing_group, normal);
                triangle.corner_indices[NORMAL_ROW][1] = face.vertex_indices[1];
                SmoothingGroupNormal::add(per_vertex[face.vertex_indices[1]], face.smoothing_group, normal);
                triangle.corner_indices[NORMAL_ROW][2] = mirrored ? face.vertex_indices[0] : face.vertex_indices[2];
                SmoothingGroupNormal::add(per_vertex[face.vertex_indices[mirrored ? 0 : 2]], face.smoothing_group, normal);
            }
            front_triangles.push_back(triangle);
            if (!back_face) {
                continue;
            }
            triangle.reversed = true;
            std::swap(triangle.corner_indices[POSITION_ROW][0], triangle.corner_indices[POSITION_ROW][2]);
            std::swap(triangle.corner_indices[UV_ROW][0], triangle.corner_indices[UV_ROW][2]);
            if (face.smoothing_group == 0) {
                unit_normal = {.x = -unit_normal.x, .y = -unit_normal.y, .z = -unit_normal.z};
                auto const index = static_cast<std::int32_t>(normals.index_or_add(unit_normal));
                triangle.corner_indices[NORMAL_ROW] = {index, index, index};
            } else {
                triangle.corner_indices[NORMAL_ROW][0] = mirrored ? face.vertex_indices[0] : face.vertex_indices[2];
                triangle.corner_indices[NORMAL_ROW][1] = face.vertex_indices[1];
                triangle.corner_indices[NORMAL_ROW][2] = mirrored ? face.vertex_indices[2] : face.vertex_indices[0];
            }
            back_triangles.push_back(triangle);
        }
        std::ranges::copy(back_triangles, std::back_inserter(front_triangles));
        back_triangles.clear();
        for (auto& entries : per_vertex) {
            for (auto& entry : entries) {
                auto squared_length = entry.normal.y * entry.normal.y;
                squared_length = entry.normal.x * entry.normal.x + squared_length;
                squared_length = entry.normal.z * entry.normal.z + squared_length;
                auto const length = std::sqrt(squared_length);
                if (!(length < 0x1p-22f)) {
                    auto const reciprocal = 1.0f / length;
                    entry.normal = {.x = entry.normal.x * reciprocal, .y = entry.normal.y * reciprocal, .z = entry.normal.z * reciprocal};
                    continue;
                }
                entry.normal = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
            }
        }
        for (auto& triangle : front_triangles) {
            auto const groups = triangle.smoothing_group;
            if (groups == 0) {
                continue;
            }
            for (std::size_t column = 0; column < 3; ++column) {
                auto const& entries = per_vertex[static_cast<std::size_t>(triangle.corner_indices[NORMAL_ROW][column])];
                auto const found = std::ranges::find_if(entries, [&](SmoothingGroupNormal const& entry) { return (entry.groups & groups) != 0; });
                ASSERT(found != entries.end());
                auto normal = found->normal;
                if (triangle.reversed) {
                    normal = normal * back_side_normal_factor;
                }
                triangle.corner_indices[NORMAL_ROW][column] = static_cast<std::int32_t>(normals.index_or_add(normal));
            }
        }
        auto const triangle_total = front_triangles.size();
        ASSERT(triangle_total < std::size_t(INT32_MAX));
        standard->resize_node_entries(static_cast<std::int32_t>(triangle_total), false);
        for (std::size_t triangle_index = 0; triangle_index != triangle_total; ++triangle_index) {
            auto const& triangle = front_triangles[triangle_index];
            auto* const container = standard->node_container();
            auto* const entry = container->face(static_cast<std::int32_t>(triangle_index));
            entry->material = triangle.material;
            for (std::size_t column = 0; column != 3; ++column) {
                entry->vertices[column] = static_cast<std::int32_t>(corner_lookup.index_or_add(
                    triangle.corner_indices[POSITION_ROW][column], triangle.corner_indices[NORMAL_ROW][column],
                    triangle.corner_indices[UV_ROW][column], UNASSIGNED_CORNER_INDEX, UNASSIGNED_CORNER_INDEX));
            }
        }
        auto const corner_total = corner_lookup.lookup.size();
        ASSERT(corner_total < std::size_t(INT32_MAX));
        standard->resize_vertices(static_cast<std::int32_t>(corner_total), false);
        for (auto const& [key, slot] : corner_lookup.lookup) {
            auto& vertex = standard->vertices[static_cast<std::uint32_t>(slot)];
            vertex.position = positions.values[static_cast<std::size_t>(static_cast<std::int64_t>(key[0]))];
            vertex.normal = normals.values[static_cast<std::size_t>(static_cast<std::int64_t>(key[1]))];
            if (mirrored && options->first) {
                vertex.normal = {.x = -vertex.normal.x, .y = -vertex.normal.y, .z = -vertex.normal.z};
            }
            vertex.texture_coordinates[0] = uvs.values[static_cast<std::size_t>(static_cast<std::int64_t>(key[2]))];
            vertex.texture_coordinates[1] = {.x = 0, .y = 0};
            vertex.color = 0xffffffff;
        }
    }
    if (options->head_nodes_to_cameras) {
        converted->convert_head_nodes_to_cameras(true);
    }
    converted->build_key_caches();
    converted->remove_unused_materials();
    return result;
}
}
