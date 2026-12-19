#include "engine/gltf_export.hpp"

#include "engine/allege.hpp"
#include "engine/engine_init_parameters.hpp"
#include "engine/gltf_asset.hpp"
#include "engine/job_state.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/material.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/model.hpp"
#include "engine/node_cache.hpp"
#include "engine/standard_mesh.hpp"
#include "third_party/tinygltf/tinygltf.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace engine {

namespace {

constexpr std::int32_t SMALL_INDEX_LIMIT = 0xfffe;
constexpr std::size_t MATRIX_COMPONENT_COUNT = 16;

void append_bytes(std::vector<std::uint8_t>& bytes, void const* data, std::size_t size) {
    auto const* const first = static_cast<std::uint8_t const*>(data);
    bytes.insert(bytes.end(), first, first + size);
}

void append_float(std::vector<std::uint8_t>& bytes, float value) {
    append_bytes(bytes, &value, sizeof(value));
}

void append_unsigned_short(std::vector<std::uint8_t>& bytes, std::uint16_t value) {
    append_bytes(bytes, &value, sizeof(value));
}

void append_unsigned_int(std::vector<std::uint8_t>& bytes, std::uint32_t value) {
    append_bytes(bytes, &value, sizeof(value));
}

void append_color(std::vector<std::uint8_t>& bytes, std::uint32_t color) {
    bytes.push_back(static_cast<std::uint8_t>(color & 0xffU));
    bytes.push_back(static_cast<std::uint8_t>((color >> 8) & 0xffU));
    bytes.push_back(static_cast<std::uint8_t>((color >> 16) & 0xffU));
    bytes.push_back(static_cast<std::uint8_t>(color >> 24));
}

}

GltfAssetReference convert_model_to_gltf(JobState&, Model* model, GltfExportAttribute attributes) {
    GltfAssetReference result;
    if (model == nullptr) {
        return result;
    }
    auto* const asset = new GltfAsset();
    auto* const gltf = new tinygltf::Model();
    asset->model.reset(gltf);
    result.reset(asset);
    gltf->asset.generator = EngineInitParameters::instance().application_name + " glTF Exporter";
    gltf->asset.version = "2.0";
    gltf->scenes.emplace_back();
    gltf->defaultScene = 0;
    std::vector<std::uint8_t> bytes;
    for (auto const& material : model->materials) {
        auto* const source = static_cast<Material*>(material.get());
        auto name = source->name;
        if (name.empty()) {
            std::vector<std::string> taken_names;
            for (auto const& other : model->materials) {
                auto const& other_name = static_cast<Material*>(other.get())->name;
                if (!other_name.empty()) {
                    taken_names.push_back(other_name);
                }
            }
            for (auto const& exported : gltf->materials) {
                taken_names.push_back(exported.name);
            }
            for (std::int32_t number = 0;; ++number) {
                name = "emptymatname" + std::to_string(number);
                if (std::find(taken_names.begin(), taken_names.end(), name) == taken_names.end()) {
                    break;
                }
            }
        }
        gltf->materials.emplace_back();
        gltf->materials.back().name = name;
        if (!source->texture.text.empty()) {
            gltf->materials.back().pbrMetallicRoughness.baseColorTexture.index = asset->add_texture(source->texture);
        }
    }
    auto const mesh_total = static_cast<std::int32_t>(model->mesh_count());
    for (std::int32_t mesh_index = 0; mesh_index < mesh_total; ++mesh_index) {
        auto* const mesh = model->mesh_at(mesh_index);
        gltf->meshes.emplace_back();
        gltf->meshes.back().name = mesh->name;
        std::map<RefObject*, std::vector<std::int32_t>> groups;
        auto* const first_container = mesh->node_container();
        auto const triangle_total = first_container->face_count();
        for (std::int32_t triangle_index = 0; triangle_index < triangle_total; ++triangle_index) {
            auto* const container = mesh->node_container();
            auto* const triangle = container->face(triangle_index);
            auto* const key = triangle->material.get();
            if (key == nullptr) {
                continue;
            }
            auto& indices = groups[key];
            indices.push_back(triangle->vertices[0]);
            indices.push_back(triangle->vertices[1]);
            indices.push_back(triangle->vertices[2]);
        }
        if (groups.empty()) {
            continue;
        }
        auto const vertex_total = mesh->get_vertex_count();
        if (vertex_total == 0) {
            continue;
        }
        auto const fetch_vertex = [&](std::int32_t index, Vertex& vertex) {
            mesh->get_vertex(static_cast<std::uint32_t>(index), &vertex);
        };
        auto const push_view = [&](std::size_t start) {
            ASSERT(gltf->bufferViews.size() < std::size_t(INT32_MAX));

            auto const index = static_cast<std::int32_t>(gltf->bufferViews.size());
            auto& view = gltf->bufferViews.emplace_back();
            view.buffer = 0;
            view.byteOffset = start;
            view.byteLength = bytes.size() - start;
            return index;
        };
        auto const push_accessor = [&](std::int32_t view, std::int32_t component_type, std::int32_t type, bool normalized) {
            ASSERT(gltf->accessors.size() < std::size_t(INT32_MAX));

            auto const index = static_cast<std::int32_t>(gltf->accessors.size());
            auto& accessor = gltf->accessors.emplace_back();
            accessor.bufferView = view;
            accessor.componentType = component_type;
            accessor.type = type;
            accessor.normalized = normalized;
            accessor.count = static_cast<std::size_t>(static_cast<std::int64_t>(
                mesh->get_vertex_count()));
            return index;
        };
        Vertex vertex;
        auto position_start = bytes.size();
        float minimum_x = 0;
        float minimum_y = 0;
        float minimum_z = 0;
        float maximum_x = 0;
        float maximum_y = 0;
        float maximum_z = 0;
        if (vertex_total >= 1) {
            fetch_vertex(0, vertex);
            append_float(bytes, vertex.position.x);
            append_float(bytes, vertex.position.y);
            append_float(bytes, vertex.position.z);
            minimum_x = vertex.position.x;
            minimum_y = vertex.position.y;
            minimum_z = vertex.position.z;
            maximum_x = minimum_x;
            maximum_y = minimum_y;
            maximum_z = minimum_z;
            for (std::int32_t index = 1; index != vertex_total; ++index) {
                fetch_vertex(index, vertex);
                append_float(bytes, vertex.position.x);
                append_float(bytes, vertex.position.y);
                append_float(bytes, vertex.position.z);
                minimum_x = vertex.position.x < minimum_x ? vertex.position.x : minimum_x;
                maximum_x = vertex.position.x > maximum_x ? vertex.position.x : maximum_x;
                minimum_y = vertex.position.y < minimum_y ? vertex.position.y : minimum_y;
                maximum_y = vertex.position.y > maximum_y ? vertex.position.y : maximum_y;
                minimum_z = vertex.position.z < minimum_z ? vertex.position.z : minimum_z;
                maximum_z = vertex.position.z > maximum_z ? vertex.position.z : maximum_z;
            }
        }
        auto const position_view = push_view(position_start);
        auto const position_accessor = push_accessor(position_view, TINYGLTF_COMPONENT_TYPE_FLOAT, TINYGLTF_TYPE_VEC3, false);
        {
            auto& accessor = gltf->accessors.back();
            accessor.maxValues.push_back(static_cast<double>(maximum_x));
            accessor.maxValues.push_back(static_cast<double>(maximum_y));
            accessor.maxValues.push_back(static_cast<double>(maximum_z));
            accessor.minValues.push_back(static_cast<double>(minimum_x));
            accessor.minValues.push_back(static_cast<double>(minimum_y));
            accessor.minValues.push_back(static_cast<double>(minimum_z));
        }
        auto const normal_start = bytes.size();
        for (std::int32_t index = 0; index < vertex_total; ++index) {
            fetch_vertex(index, vertex);
            append_float(bytes, vertex.normal.x);
            append_float(bytes, vertex.normal.y);
            append_float(bytes, vertex.normal.z);
        }
        auto const normal_view = push_view(normal_start);
        auto const normal_accessor = push_accessor(normal_view, TINYGLTF_COMPONENT_TYPE_FLOAT, TINYGLTF_TYPE_VEC3, false);
        auto const texture_start = bytes.size();
        for (std::int32_t index = 0; index < vertex_total; ++index) {
            fetch_vertex(index, vertex);
            append_float(bytes, vertex.texture_coordinates[0].x);
            append_float(bytes, 1.0f - vertex.texture_coordinates[0].y);
        }
        auto const texture_view = push_view(texture_start);
        auto const texture_accessor = push_accessor(texture_view, TINYGLTF_COMPONENT_TYPE_FLOAT, TINYGLTF_TYPE_VEC2, false);
        std::int32_t second_texture_accessor = -1;
        if (has_flag(attributes, GltfExportAttribute::second_texture_coordinates)) {
            auto const second_texture_start = bytes.size();
            for (std::int32_t index = 0; index < vertex_total; ++index) {
                fetch_vertex(index, vertex);
                append_float(bytes, vertex.texture_coordinates[1].x);
                append_float(bytes, 1.0f - vertex.texture_coordinates[1].y);
            }
            auto const second_texture_view = push_view(second_texture_start);
            second_texture_accessor =
                push_accessor(second_texture_view, TINYGLTF_COMPONENT_TYPE_FLOAT, TINYGLTF_TYPE_VEC2, false);
        }
        std::int32_t color_accessor_index = -1;
        if (has_flag(attributes, GltfExportAttribute::color)) {
            auto const color_start = bytes.size();
            for (std::int32_t index = 0; index < vertex_total; ++index) {
                fetch_vertex(index, vertex);
                append_color(bytes, vertex.color);
            }
            auto const color_view = push_view(color_start);
            color_accessor_index = push_accessor(color_view, TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE, TINYGLTF_TYPE_VEC4, true);
        }
        std::int32_t second_color_accessor_index = -1;
        if (has_flag(attributes, GltfExportAttribute::second_color)) {
            auto const second_color_start = bytes.size();
            for (std::int32_t index = 0; index < vertex_total; ++index) {
                std::uint32_t color = 0;
                if (!mesh->get_vertex_attribute(MeshAttributeType::packed_color, 2, index, &color)) {
                    color = 0;
                }
                append_color(bytes, color);
            }
            auto const second_color_view = push_view(second_color_start);
            second_color_accessor_index =
                push_accessor(second_color_view, TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE, TINYGLTF_TYPE_VEC4, true);
        }
        for (auto const& group : groups) {
            auto const material_index = model->material_index(group.first);
            if (material_index == -1) {
                continue;
            }
            ASSERT(gltf->bufferViews.size() < std::size_t(INT32_MAX));

            auto const view_index = static_cast<std::int32_t>(gltf->bufferViews.size());
            auto const index_start = bytes.size();
            auto const small_indices = vertex_total <= SMALL_INDEX_LIMIT;
            for (auto const index : group.second) {
                if (small_indices) {
                    append_unsigned_short(bytes, static_cast<std::uint16_t>(index));
                } else {
                    append_unsigned_int(bytes, static_cast<std::uint32_t>(index));
                }
            }
            {
                auto& view = gltf->bufferViews.emplace_back();
                view.buffer = 0;
                view.byteOffset = index_start;
                view.byteLength = bytes.size() - index_start;
            }
            ASSERT(gltf->accessors.size() < std::size_t(INT32_MAX));

            auto const index_accessor = static_cast<std::int32_t>(gltf->accessors.size());
            {
                auto& accessor = gltf->accessors.emplace_back();
                accessor.bufferView = view_index;
                accessor.componentType = small_indices ? TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT : TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT;
                accessor.type = TINYGLTF_TYPE_SCALAR;
                accessor.count = group.second.size();
            }
            auto& primitive = gltf->meshes.back().primitives.emplace_back();
            primitive.material = material_index;
            primitive.indices = index_accessor;
            primitive.attributes["POSITION"] = position_accessor;
            primitive.attributes["NORMAL"] = normal_accessor;
            primitive.attributes["TEXCOORD_0"] = texture_accessor;
            if (second_texture_accessor != -1) {
                primitive.attributes["TEXCOORD_1"] = second_texture_accessor;
            }
            if (color_accessor_index != -1) {
                primitive.attributes["COLOR_0"] = color_accessor_index;
            }
            if (second_color_accessor_index != -1) {
                primitive.attributes["COLOR_1"] = second_color_accessor_index;
            }
            primitive.mode = TINYGLTF_MODE_TRIANGLES;
        }
    }
    NodeCache cache;
    auto const node_total = static_cast<std::int32_t>(model->node_count());
    for (std::int32_t node_index = 0; node_index < node_total; ++node_index) {
        auto* const node = model->node_at(node_index);
        gltf->nodes.emplace_back();
        auto& gltf_node = gltf->nodes.back();
        gltf_node.name = node->name;
        if (auto const parent = node->parent; parent == nullptr) {
            gltf->scenes.back().nodes.push_back(node_index);
        }
        for (std::int32_t child_index = 0; child_index != node_total; ++child_index) {
            if (child_index == node_index) {
                continue;
            }
            auto* const child = model->node_at(child_index);
            if (auto const child_parent = child->parent; child_parent != nullptr) {
                if (child_parent.get() != node) {
                    continue;
                }
            } else if (node != nullptr) {
                continue;
            }
            gltf_node.children.push_back(child_index);
        }
        auto runtime = cache.acquire(node);
        runtime->update(0.0);
        Matrix4x4<float> matrix;
        convert_to_matrix4x4<float, float>(runtime->local, matrix);
        auto const components = column_major_values(matrix);
        for (std::size_t component = 0; component != MATRIX_COMPONENT_COUNT; ++component) {
            gltf_node.matrix.push_back(static_cast<double>(components[component]));
        }
        auto* const owner = node->owner.get();
        if (owner != nullptr && owner->mesh != nullptr) {
            auto const mesh_index = model->mesh_index(owner->mesh.get());
            if (mesh_index != -1) {
                gltf_node.mesh = mesh_index;
            }
        }
    }
    gltf->buffers.emplace_back();
    gltf->buffers.back().data = bytes;
    return result;
}

}
