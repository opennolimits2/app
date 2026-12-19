#include "engine/lightwave/object_lwo2.hpp"

#include "engine/allege.hpp"
#include "engine/angle.hpp"
#include "engine/converted_triangle.hpp"
#include "engine/corner_indices.hpp"
#include "engine/exact_vector2_order.hpp"
#include "engine/exact_vector3_order.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/lightwave/discontinuous_uv_map_lwo2.hpp"
#include "engine/lightwave/layer_lwo2.hpp"
#include "engine/lightwave/lightwave_conversion.hpp"
#include "engine/lightwave/lightwave_export.hpp"
#include "engine/lightwave/lightwave_object.hpp"
#include "engine/lightwave/lightwave_scene.hpp"
#include "engine/lightwave/lightwave_vertex_normals.hpp"
#include "engine/lightwave/point_list_lwo2.hpp"
#include "engine/lightwave/polygon_lwo2.hpp"
#include "engine/lightwave/still_clip_lwo2.hpp"
#include "engine/lightwave/surface_lwo2.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/material.hpp"
#include "engine/mesh_conversion.hpp"
#include "engine/model.hpp"
#include "engine/node.hpp"
#include "engine/node_owner.hpp"
#include "engine/scene_model_loading.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/tolerance_vector3_order.hpp"
#include "engine/vector.hpp"
#include "engine/vertex.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace engine::lightwave {
StillClip_LWO2 const* Object_LWO2::still_clip_with_file(std::int32_t image) const {
    auto const* clip = find_clip(image);
    if (clip == nullptr || !clip->is_still) {
        return nullptr;
    }
    auto const* still = static_cast<StillClip_LWO2 const*>(clip);
    if (still->file_name.empty()) {
        return nullptr;
    }
    return still;
}
}

namespace engine {
namespace {
using namespace lightwave;

constexpr std::size_t MAXIMUM_VALUE_COUNT = 0x7ffffffd;

constexpr std::uint64_t MAXIMUM_SIZE = 0x7ffffffe;

constexpr std::int32_t ALL_LAYERS = -1;

constexpr std::size_t POSITION_ROW = 0;

constexpr std::size_t UV_ROW = 1;

constexpr std::size_t SECOND_UV_ROW = 2;

constexpr std::size_t NORMAL_ROW = 3;

Vector3<float> smoothed_normal(std::vector<VertexNormalSample> const& samples, Surface_LWO2 const* surface, Vector3<float> const& unit_normal,
                               double smoothing_angle) {
    Vector3<float> sum;
    for (auto const& sample : samples) {
        if (sample.surface != surface) {
            continue;
        }
        auto const angle = angle_between<float>(sample.unit_normal, unit_normal, true);
        if (!(angle <= smoothing_angle)) {
            continue;
        }
        sum.x = sample.normal.x + sum.x;
        sum.y = sample.normal.y + sum.y;
        sum.z = sample.normal.z + sum.z;
    }
    return normalized(sum);
}

ConvertedTriangle& append_triangle(std::vector<ConvertedTriangle>& triangles) {
    return triangles.emplace_back();
}

struct CornerValues {
    std::array<Vector3<float>, 3> positions;
    std::array<Vector3<float>, 3> normals;
    std::array<Vector2<float>, 3> uvs;
    std::array<Vector2<float>, 3> second_uvs;
    std::array<PackedColor, 3> colors;
};

struct IndexSets {
    Vector3Indices positions{MAXIMUM_VALUE_COUNT};
    Vector2Indices uvs{MAXIMUM_VALUE_COUNT};
    Vector2Indices second_uvs{MAXIMUM_VALUE_COUNT};
    NormalIndices normals{MAXIMUM_VALUE_COUNT};
    IdentifierIndices colors{MAXIMUM_VALUE_COUNT};
};

void index_corner(IndexSets& indices, ConvertedTriangle& triangle, std::size_t column, Vector3<float> const& position,
                  Vector3<float> const& normal, Vector2<float> const& uv, Vector2<float> const& second_uv, PackedColor const& color) {
    triangle.corner_indices[POSITION_ROW][column] = static_cast<std::int32_t>(indices.positions.index_or_add(position));
    triangle.corner_indices[NORMAL_ROW][column] = static_cast<std::int32_t>(indices.normals.index_or_add(normal));
    triangle.corner_indices[UV_ROW][column] = static_cast<std::int32_t>(indices.uvs.index_or_add(uv));
    triangle.corner_indices[SECOND_UV_ROW][column] = static_cast<std::int32_t>(indices.second_uvs.index_or_add(second_uv));
    triangle.corner_indices[4][column] = static_cast<std::int32_t>(indices.colors.index_or_add(color.channels));
}

void fill_front_triangle(IndexSets& indices, ConvertedTriangle& triangle, CornerValues& values) {
    index_corner(indices, triangle, 0, values.positions[0], values.normals[0], values.uvs[0], values.second_uvs[0], values.colors[0]);
    index_corner(indices, triangle, 1, values.positions[1], values.normals[1], values.uvs[1], values.second_uvs[1], values.colors[1]);
    index_corner(indices, triangle, 2, values.positions[2], values.normals[2], values.uvs[2], values.second_uvs[2], values.colors[2]);
}

void fill_back_triangle(IndexSets& indices, ConvertedTriangle& triangle, CornerValues& values, float normal_scale) {
    values.normals[2] = negated(values.normals[2]) * normal_scale;
    index_corner(indices, triangle, 0, values.positions[2], values.normals[2], values.uvs[2], values.second_uvs[2], values.colors[2]);
    values.normals[1] = negated(values.normals[1]) * normal_scale;
    index_corner(indices, triangle, 1, values.positions[1], values.normals[1], values.uvs[1], values.second_uvs[1], values.colors[1]);
    values.normals[0] = negated(values.normals[0]) * normal_scale;
    index_corner(indices, triangle, 2, values.positions[0], values.normals[0], values.uvs[0], values.second_uvs[0], values.colors[0]);
}
}

IntrusivePointer<Model> lightwave::Object_LWO2::convert(JobState& job, FilePath const& directory, std::int32_t layer_selector, std::uint8_t first,
                                                        std::uint8_t second, bool mark_back_sides, float scale) {
    std::map<Surface_LWO2 const*, SurfaceConversion_LWO2> contexts;
    std::map<Layer_LWO2 const*, IntrusivePointer<Node>> layer_nodes;
    std::vector<std::int32_t> triangulated;
    std::vector<std::vector<VertexNormalSample>> normal_sets;
    auto* const model = new Model();
    IntrusivePointer<Model> result{model};
    model->source_path.assign(directory);
    IndexSets indices;
    std::vector<ConvertedTriangle> front_triangles;
    std::vector<ConvertedTriangle> back_triangles;
    auto const double_sided_allowed = (second & 1) != 0;
    auto const back_side_normal_scale = mark_back_sides ? 0.25f : 1.0f;
    {
        auto material = Material::create();
        material->reset();
        SurfaceConversion_LWO2 conversion;
        conversion.reset(this);
        conversion.reference.pointer = IntrusivePointer<RefObject>::retained(material.get());
        contexts.try_emplace(static_cast<Surface_LWO2 const*>(nullptr), conversion);
        model->add_material(material.get(), true);
    }
    auto const surface_count = static_cast<std::int32_t>(surfaces.size());
    for (std::int32_t surface_index = 0; surface_index < surface_count; ++surface_index) {
        auto* const surface = surfaces[static_cast<std::uint32_t>(surface_index)].get();
        SurfaceConversion_LWO2 conversion;
        conversion.reset(this);
        surface->convert_surface(job, this, &conversion, double_sided_allowed);
        contexts.try_emplace(surface, conversion);
        model->add_material(conversion.reference.pointer.get(), true);
    }
    auto const layer_total = static_cast<std::int32_t>(layers.size());
    auto const keep_pivot = layer_selector == ALL_LAYERS || (first & 1) != 0;
    for (std::int32_t layer_index = 0; layer_index < layer_total; ++layer_index) {
        auto* const layer = layer_at(static_cast<std::uint16_t>(layer_index));
        auto const selected = layer_selector == ALL_LAYERS || layer_selector - 1 == layer_index;
        if (layer == nullptr || !selected) {
            continue;
        }
        CornerIndices corner_lookup;
        auto mesh = create_standard_mesh();
        model->add_mesh(mesh.get());
        front_triangles.clear();
        back_triangles.clear();
        Vector3Indices::clear(&indices.positions);
        Vector2Indices::clear(&indices.uvs);
        Vector2Indices::clear(&indices.second_uvs);
        NormalIndices::clear(&indices.normals);
        IdentifierIndices::clear(&indices.colors);
        mesh->set_name(layer->name);
        auto const polygon_list_count = static_cast<std::int32_t>(layer->polygon_lists.size());
        for (std::int32_t list_index = 0; list_index < polygon_list_count; ++list_index) {
            auto* const polygons = layer->polygon_lists[static_cast<std::uint32_t>(list_index)].get();
            auto* const points = polygons->points;
            auto const point_count = static_cast<std::uint64_t>(static_cast<std::int64_t>(points->count));
            normal_sets.clear();
            normal_sets.resize(point_count);
            for (std::int32_t point_index = 0; point_index < static_cast<std::int32_t>(point_count); ++point_index) {
                normal_sets[static_cast<std::uint32_t>(point_index)].clear();
            }
            auto const polygon_count = static_cast<std::int32_t>(polygons->polygons.size());
            for (std::int32_t polygon_index = 0; polygon_index < polygon_count; ++polygon_index) {
                auto const* const polygon = polygons->polygons[static_cast<std::uint32_t>(polygon_index)].get();
                auto const* const surface = polygon->surface;
                if (surface == nullptr) {
                    continue;
                }
                auto const corner_count = polygon->vertex_count;
                if (!(surface->smoothing_angle > 0.0f) || corner_count < 3) {
                    continue;
                }
                auto const* const vertices = polygon->vertices.data();
                auto const& first_point = points->points[vertices[0]];
                auto const& second_point = points->points[vertices[1]];
                auto const& last_point = points->points[vertices[corner_count - 1]];
                Vector3<float> const from_last = {
                    .x = first_point.x - last_point.x, .y = first_point.y - last_point.y, .z = last_point.z - first_point.z};
                Vector3<float> const from_second = {
                    .x = first_point.x - second_point.x, .y = first_point.y - second_point.y, .z = second_point.z - first_point.z};
                Vector3<float> raw_normal;
                cross_dispatched(from_last, from_second, raw_normal);
                auto const unit_normal = normalized(raw_normal);
                for (std::int32_t corner = 0; corner < corner_count; ++corner) {
                    normal_sets[vertices[corner]].push_back(
                        {.unit_normal = unit_normal, .normal = raw_normal, .surface = surface});
                }
            }
            for (std::int32_t polygon_index = 0; polygon_index < polygon_count; ++polygon_index) {
                auto const* const polygon = polygons->polygons[static_cast<std::uint32_t>(polygon_index)].get();
                auto const* const surface = polygon->surface;
                auto smoothing_angle = 0.0f;
                auto smoothing = false;
                std::int32_t sides = 1;
                if (surface != nullptr) {
                    smoothing_angle = surface->smoothing_angle;
                    smoothing = smoothing_angle > 0.0f;
                    if (!double_sided_allowed) {
                        sides = surface->double_sided ? 2 : 1;
                    }
                }
                points->triangulate_polygon(polygon, &triangulated);
                if (triangulated.size() < 3) {
                    continue;
                }
                auto const triangle_count = std::max<std::size_t>(triangulated.size() / 3, 1);
                auto const smoothing_limit = static_cast<double>(smoothing_angle);
                for (std::size_t triangle_index = 0; triangle_index != triangle_count; ++triangle_index) {
                    auto const* const corners = &triangulated[triangle_index * 3];
                    auto const first_index = corners[0];
                    auto const second_index = corners[1];
                    auto const third_index = corners[2];
                    CornerValues values;
                    values.positions[2] = points->scaled_point(first_index, scale);
                    values.positions[1] = points->scaled_point(second_index, scale);
                    values.positions[0] = points->scaled_point(third_index, scale);
                    std::array<std::int32_t, 3> const point_indices = {third_index, second_index, first_index};
                    Vector3<float> unit_normal;
                    Vector3<float> normal;
                    if (!triangle_normal(values.positions[0], values.positions[1], values.positions[2], unit_normal, normal)) {
                        continue;
                    }
                    auto& context = contexts.find(surface)->second;
                    auto* const material = context.reference.pointer.get();
                    context.texture_coordinates(polygons, polygon_index, &point_indices, &values.uvs, &values.second_uvs);
                    context.vertex_colors(polygons, polygon, &point_indices, &values.colors);
                    if (smoothing) {
                        values.normals[0] =
                            smoothed_normal(normal_sets[static_cast<std::size_t>(third_index)], surface, unit_normal, smoothing_limit);
                        values.normals[1] =
                            smoothed_normal(normal_sets[static_cast<std::size_t>(second_index)], surface, unit_normal, smoothing_limit);
                        values.normals[2] =
                            smoothed_normal(normal_sets[static_cast<std::size_t>(first_index)], surface, unit_normal, smoothing_limit);
                    } else {
                        values.normals = {unit_normal, unit_normal, unit_normal};
                    }
                    for (std::int32_t side = 0; side < sides; ++side) {
                        auto& triangle = append_triangle(side == 0 ? front_triangles : back_triangles);
                        triangle.set_material(material);
                        if (side == 0) {
                            fill_front_triangle(indices, triangle, values);
                        } else {
                            fill_back_triangle(indices, triangle, values, back_side_normal_scale);
                        }
                        triangle.smoothing_group = 0;
                        triangle.reversed = side != 0;
                    }
                }
            }
        }
        for (auto const& triangle : back_triangles) {
            front_triangles.push_back(triangle);
        }
        back_triangles.clear();
        auto const triangle_total = front_triangles.size();
        ASSERT(triangle_total <= MAXIMUM_SIZE);
        mesh->faces.resize_faces(static_cast<std::int32_t>(triangle_total), false);
        for (std::size_t triangle_index = 0; triangle_index != triangle_total; ++triangle_index) {
            auto const& triangle = front_triangles[triangle_index];
            auto& entry = mesh->faces.faces[triangle_index];
            entry.material = triangle.material;
            for (std::size_t column = 0; column != 3; ++column) {
                entry.vertices[column] = static_cast<std::int32_t>(corner_lookup.index_or_add(
                    triangle.corner_indices[POSITION_ROW][column], triangle.corner_indices[NORMAL_ROW][column],
                    triangle.corner_indices[UV_ROW][column], triangle.corner_indices[SECOND_UV_ROW][column],
                    triangle.corner_indices[4][column]));
            }
        }
        auto const corner_total = corner_lookup.lookup.size();
        ASSERT(corner_total <= MAXIMUM_SIZE);
        mesh->resize_vertices(static_cast<std::int32_t>(corner_total), false);
        mesh->clear_vertices();
        for (auto const& [key, slot] : corner_lookup.lookup) {
            auto& vertex = mesh->vertices[static_cast<std::uint32_t>(slot)];
            vertex.position = indices.positions.values[static_cast<std::size_t>(static_cast<std::int64_t>(key[0]))];
            vertex.normal = indices.normals.values[static_cast<std::size_t>(static_cast<std::int64_t>(key[1]))];
            vertex.texture_coordinates[0] = indices.uvs.values[static_cast<std::size_t>(static_cast<std::int64_t>(key[2]))];
            vertex.texture_coordinates[1] = indices.second_uvs.values[static_cast<std::size_t>(static_cast<std::int64_t>(key[3]))];
            vertex.color = indices.colors.values[static_cast<std::size_t>(static_cast<std::int64_t>(key[4]))];
        }
        auto node = create_node();
        {
            auto owner = create_node_owner();
            owner->set_mesh(mesh.get());
            auto moved_owner = std::move(owner);
            node->set_owner(moved_owner);
        }
        node->set_name(mesh->name);
        if (!keep_pivot) {
            node->set_pivot({.x = layer->pivot.x * scale, .y = layer->pivot.y * scale, .z = -layer->pivot.z * scale});
        }
        model->add_node(node.get());
        auto const [position, inserted] = layer_nodes.try_emplace(layer);
        if (inserted) {
            position->second = IntrusivePointer<Node>::retained(node.get());
        }
    }
    if (layer_selector == ALL_LAYERS && (first & 1) != 0) {
        for (std::int32_t layer_index = 0; layer_index < layer_total; ++layer_index) {
            auto* const layer = layer_at(static_cast<std::uint16_t>(layer_index));
            if (layer == nullptr) {
                continue;
            }
            auto const child = layer_nodes.find(layer);
            if (child == layer_nodes.end()) {
                continue;
            }
            auto* const node = child->second.get();
            Vector3<float> parent_pivot = {.x = 0, .y = 0, .z = 0};
            auto const parent_number = layer->parent;
            if (parent_number != UINT16_MAX && layer_total > parent_number) {
                auto* const parent_layer = layer_at(parent_number);
                if (parent_layer != nullptr) {
                    auto const parent = layer_nodes.find(parent_layer);
                    if (parent != layer_nodes.end() && node != nullptr) {
                        auto* const parent_node = parent->second.get();
                        if (parent_node != nullptr) {
                            parent_pivot = parent_layer->pivot;
                            node->set_parent(parent_node);
                        }
                    }
                }
            }
            node->set_pivot({.x = layer->pivot.x * scale, .y = layer->pivot.y * scale, .z = -layer->pivot.z * scale});
            node->resize_translation_keys(1, false);
            auto const offset_z = layer->pivot.z - parent_pivot.z;
            auto const offset_x = layer->pivot.x - parent_pivot.x;
            auto const offset_y = layer->pivot.y - parent_pivot.y;
            node->flags |= NodeFlag::translation_keys_invalid;
            auto& key = node->translation_keys[0];
            key.time = 0;
            key.value = {.x = offset_x * scale, .y = offset_y * scale, .z = -offset_z * scale};
        }
    }
    model->build_key_caches();
    model->remove_unused_materials();
    return result;
}

std::int32_t lightwave::Object_LWO2::find_or_add_still_clip(std::string const& file_name, bool create) {
    auto const count = clips.size();
    for (std::size_t index = 0; index < count; ++index) {
        auto* const candidate = clips[index].get();
        if (candidate == nullptr) {
            continue;
        }
        auto* const clip = dynamic_cast<StillClip_LWO2*>(candidate);
        if (clip == nullptr) {
            continue;
        }
        if (clip->file_name == file_name) {
            return clip->index;
        }
    }
    if (!create) {
        return 0;
    }
    auto const index = static_cast<std::int32_t>(count);
    clips.push_back(std::make_unique<StillClip_LWO2>(index, file_name));
    return index;
}

void lightwave::Object_LWO2::export_mesh_vertices(PointList_LWO2* points, MeshBase* mesh, LightWaveExportFlag flags) {
    auto const vertex_count = mesh->get_vertex_count();
    points->resize(vertex_count);
    UVMap_LWO2* uv_map = add_uv_map(points, "UV Map");
    UVMap_LWO2* second_uv_map = nullptr;
    if (has_flag(flags, LightWaveExportFlag::second_uv_map)) {
        second_uv_map = add_uv_map(points, "UV Map 2");
    }
    RGBAMap_LWO2* color_map = nullptr;
    if (has_flag(flags, LightWaveExportFlag::vertex_colors)) {
        color_map = add_rgba_map(points, "RGBA Map");
    }
    for (std::int32_t index = 0; index < vertex_count; ++index) {
        Vertex vertex;
        mesh->get_vertex(static_cast<std::uint32_t>(index), &vertex);
        points->points[index].x = vertex.position.x;
        points->points[index].y = vertex.position.y;
        points->points[index].z = -vertex.position.z;
        if (uv_map != nullptr) {
            uv_map->values[index].u = vertex.texture_coordinates[0].x;
            uv_map->values[index].v = vertex.texture_coordinates[0].y;
            uv_map->values[index].assigned = true;
        }
        if (second_uv_map != nullptr) {
            second_uv_map->values[index].u = vertex.texture_coordinates[1].x;
            second_uv_map->values[index].v = vertex.texture_coordinates[1].y;
            second_uv_map->values[index].assigned = true;
        }
        if (color_map != nullptr) {
            auto& value = color_map->values[index];
            value.red = static_cast<float>(vertex.color & 0xffU) / 255.0f;
            value.green = static_cast<float>((vertex.color >> 8) & 0xffU) / 255.0f;
            value.blue = static_cast<float>((vertex.color >> 16) & 0xffU) / 255.0f;
            value.alpha = static_cast<float>(vertex.color >> 24) / 255.0f;
            value.assigned = true;
        }
    }
}
}

namespace engine::lightwave {
namespace {
template <typename Map>
Map* find_map_by_points(std::vector<std::unique_ptr<Map>> const& maps, char const* name, PointList_LWO2 const* points) {
    for (auto const& map : maps) {
        if (map->points == points && map->name == name) {
            return map.get();
        }
    }
    return nullptr;
}
}

Layer_LWO2* Object_LWO2::layer(std::uint16_t number) {
    std::size_t const index = number;
    if (layers.size() <= index) {
        layers.resize(index + 1);
    }
    if (auto* existing = layers[index].get(); existing != nullptr) {
        return existing;
    }
    layers[index] = std::make_unique<Layer_LWO2>();
    layers[index]->number = number;
    ++layer_count;
    return layers[index].get();
}

Layer_LWO2* Object_LWO2::layer_at(std::uint32_t index) {
    while (layers.size() <= index) {
        layers.push_back(nullptr);
    }
    return layers[index].get();
}

Surface_LWO2* Object_LWO2::surface(std::string const& name, bool create) {
    for (auto const& candidate : surfaces) {
        if (candidate->name == name) {
            return candidate.get();
        }
    }
    if (!create) {
        return nullptr;
    }
    surfaces.push_back(Surface_LWO2::create(name));
    return surfaces.back().get();
}

UVMap_LWO2* Object_LWO2::add_uv_map(PointList_LWO2* points, std::string const& name) {
    auto map = std::make_unique<UVMap_LWO2>(UVMap_LWO2{.name = name, .points = points});
    auto const count = points->count;
    map->count = count;
    if (count >= 1) {
        map->values.resize(static_cast<std::uint32_t>(count));
    }
    uv_maps.push_back(std::move(map));
    return uv_maps.back().get();
}

DiscontinuousUVMap_LWO2* Object_LWO2::add_discontinuous_uv_map(PolygonList_LWO2* polygons, std::string const& name) {
    discontinuous_uv_maps.push_back(std::make_unique<DiscontinuousUVMap_LWO2>(DiscontinuousUVMap_LWO2{.name = name, .values = {}, .polygons = polygons}));
    return discontinuous_uv_maps.back().get();
}

RGBMap_LWO2* Object_LWO2::add_rgb_map(PointList_LWO2* points, std::string const& name) {
    auto map = std::make_unique<RGBMap_LWO2>(RGBMap_LWO2{.name = name, .points = points});
    auto const count = points->count;
    map->count = count;
    if (count >= 1) {
        map->values.resize(static_cast<std::uint32_t>(count));
    }
    rgb_maps.push_back(std::move(map));
    return rgb_maps.back().get();
}

RGBAMap_LWO2* Object_LWO2::add_rgba_map(PointList_LWO2* points, std::string const& name) {
    auto map = std::make_unique<RGBAMap_LWO2>(RGBAMap_LWO2{.name = name, .points = points});
    auto const count = points->count;
    map->count = count;
    if (count >= 1) {
        map->values.resize(static_cast<std::uint32_t>(count));
    }
    rgba_maps.push_back(std::move(map));
    return rgba_maps.back().get();
}

WeightMap_LWO2* Object_LWO2::add_weight_map(PointList_LWO2* points, std::string const& name) {
    weight_maps.push_back(std::make_unique<WeightMap_LWO2>(WeightMap_LWO2{.name = name, .points = points}));
    auto* const map = weight_maps.back().get();
    auto const count = points->count;
    map->count = count;
    if (count >= 1) {
        map->values.resize(static_cast<std::uint32_t>(count));
    }
    return map;
}

Clip_LWO2* Object_LWO2::find_clip(std::int32_t index) const {
    for (auto const& clip : clips) {
        if (clip->index == index) {
            return clip.get();
        }
    }
    return nullptr;
}

UVMap_LWO2* Object_LWO2::find_uv_map(char const* name, PointList_LWO2 const* points) const {
    return find_map_by_points(uv_maps, name, points);
}

DiscontinuousUVMap_LWO2* Object_LWO2::find_discontinuous_uv_map(char const* name, PolygonList_LWO2 const* polygons) const {
    for (auto const& map : discontinuous_uv_maps) {
        if (map->polygons == polygons && map->name == name) {
            return map.get();
        }
    }
    return nullptr;
}

RGBMap_LWO2* Object_LWO2::find_rgb_map(char const* name, PointList_LWO2 const* points) const {
    return find_map_by_points(rgb_maps, name, points);
}

RGBAMap_LWO2* Object_LWO2::find_rgba_map(char const* name, PointList_LWO2 const* points) const {
    return find_map_by_points(rgba_maps, name, points);
}

Object_LWO2::~Object_LWO2() {
    layers.clear();
    surfaces.clear();
    uv_maps.clear();
    rgb_maps.clear();
    rgba_maps.clear();
    discontinuous_uv_maps.clear();
    clips.clear();
    weight_maps.clear();
}
}
