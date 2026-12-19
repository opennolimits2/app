#include "engine/gltf_conversion.hpp"

#include "engine/gltf/accessor_exception.hpp"
#include "engine/gltf/gltf_vertex.hpp"
#include "engine/gltf/gltf_vertex_map.hpp"
#include "engine/gltf/primitive_accessors.hpp"
#include "engine/log_function.hpp"
#include "engine/standard_mesh.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <string>
#include <vector>

namespace engine {
namespace {
constexpr std::uint64_t MINIMUM_TRIANGLE_INDEX_COUNT = 3;

std::uint64_t decode_index(gltf::ValueAccessor& accessor, std::int32_t component_type) {
    if (component_type == TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE) {
        return accessor.decode_scalar_ubyte();
    }
    if (component_type == TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT) {
        return accessor.decode_scalar_ushort();
    }
    return accessor.decode_scalar_uint();
}

std::int32_t add_decoded_vertex(gltf::PrimitiveAccessors& accessors, gltf::GltfVertexMap& map, gltf::GltfVertex& vertex, std::uint64_t index) {
    vertex = gltf::GltfVertex{};
    accessors.decode_vertex(static_cast<std::uint32_t>(index), vertex);
    vertex.normal.normalize_unless_unit();
    return map.add_gltf_vertex(vertex);
}

void bind_accessor(tinygltf::Model const* source, std::int32_t index, gltf::ValueAccessor& target, char const* invalid_message) {
    if (!is_valid_accessor_index(source->accessors, index)) {
        gltf::throw_accessor_exception(invalid_message);
    }
    target = gltf::ValueAccessor(*source, source->accessors[index]);
}
}

void decode_gltf_indices(tinygltf::Model const* source, std::int32_t accessor_index, std::int32_t reserved_argument, std::int32_t mode,
                         gltf::PrimitiveAccessors* accessors, gltf::GltfVertexMap* map, std::vector<StandardFace>* faces,
                         ConvertedMaterial const* material, SceneLoadOptions const* options) {
    (void)reserved_argument;
    if (accessor_index < 0) {
        return;
    }
    if (source->accessors.size() <= static_cast<std::uint64_t>(accessor_index)) {
        return;
    }
    StandardFace forward;
    StandardFace backward;
    auto const double_sided = !options->lightwave_option && material->double_sided;
    auto back_side_normal_factor = -1.0f;
    if (double_sided) {
        backward.material = IntrusivePointer<RefObject>::retained(material->material.get());
        back_side_normal_factor = options->mark_back_sides ? -0.25f : -1.0f;
    }
    forward.material = IntrusivePointer<RefObject>::retained(material->material.get());
    if (mode != TINYGLTF_MODE_TRIANGLES) {
        log_warning("gltf_loader::decodeIndices: Not implemented mode: %d\n", mode);
        return;
    }
    auto const& index_source = source->accessors[accessor_index];
    if (index_source.type != TINYGLTF_TYPE_SCALAR) {
        gltf::throw_formatted_accessor_exception("gltf_loader::decodeIndices: unknown index type: %d\n", index_source.type);
    }
    auto const component_type = index_source.componentType;
    gltf::ValueAccessor accessor(*source, index_source);
    auto const index_count = index_source.count;
    if (index_count < MINIMUM_TRIANGLE_INDEX_COUNT) {
        return;
    }
    auto const valid_component_type = component_type == TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE || component_type == TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT ||
                                      component_type == TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT;
    if (!valid_component_type) {
        gltf::throw_formatted_accessor_exception("gltf_loader::decodeIndices: Not implemented componentType: %d\n", component_type);
    }
    auto const triangle_count = index_count / 3 > 1 ? index_count / 3 : 1;
    for (std::uint64_t triangle = 0; triangle != triangle_count; ++triangle) {
        gltf::GltfVertex vertex;
        for (std::size_t corner = 0; corner < 3; ++corner) {
            auto const index = decode_index(accessor, component_type);
            forward.vertices[corner] = add_decoded_vertex(*accessors, *map, vertex, index);
            if (double_sided) {
                vertex.normal = vertex.normal * back_side_normal_factor;
                backward.vertices[2 - corner] = map->add_gltf_vertex(vertex);
            }
        }
        faces->push_back(forward);
        if (double_sided) {
            faces->push_back(backward);
        }
    }
}

void convert_gltf_mesh(tinygltf::Model const* source, tinygltf::Mesh const* mesh, StandardMesh* target, ConvertedMaterials& materials,
                       SceneLoadOptions const* options) {
    auto const skinned = options->skinned_model;
    std::vector<StandardFace> entries;
    gltf::GltfVertexMap vertex_map;
    target->set_name(mesh->name);
    try {
        auto has_skinning = false;
        for (auto const& primitive : mesh->primitives) {
            auto const material = materials.find(primitive.material);
            if (material == materials.end()) {
                gltf::throw_formatted_accessor_exception("invalid material index %d", primitive.material);
            }
            gltf::PrimitiveAccessors accessors;
            for (auto const& [name, accessor_index] : primitive.attributes) {
                if (name == "POSITION") {
                    bind_accessor(source, accessor_index, accessors.position, "invalid position accessor");
                } else if (name == "NORMAL") {
                    bind_accessor(source, accessor_index, accessors.normal, "invalid normal accessor");
                } else if (name == "TEXCOORD_0") {
                    bind_accessor(source, accessor_index, accessors.texcoord_0, "invalid texcoord_0 accessor");
                } else if (name == "TEXCOORD_1") {
                    bind_accessor(source, accessor_index, accessors.texcoord_1, "invalid texcoord_1 accessor");
                } else if (name == "COLOR_0") {
                    bind_accessor(source, accessor_index, accessors.color_0, "invalid color_0 accessor");
                } else if (name == "COLOR_1") {
                    bind_accessor(source, accessor_index, accessors.color_1, "invalid color_1 accessor");
                } else if (name == "JOINTS_0" && skinned) {
                    bind_accessor(source, accessor_index, accessors.joints_0, "invalid joints_0 accessor");
                    has_skinning = true;
                } else if (name == "WEIGHTS_0" && skinned) {
                    bind_accessor(source, accessor_index, accessors.weights_0, "invalid weights_0 accessor");
                    has_skinning = true;
                }
            }
            if (!is_valid_accessor_index(source->accessors, primitive.indices)) {
                log_warning("gltf_loader::decodePrimitive: Not implemented un-indexed primitives\n");
                continue;
            }
            decode_gltf_indices(source, primitive.indices, 0, primitive.mode, &accessors, &vertex_map, &entries,
                                &material->second, options);
        }
        vertex_map.store_gltf_vertices(target, has_skinning);
        auto const face_count = entries.size();
        if (face_count >= INT32_MAX) {
            gltf::throw_accessor_exception("too many faces");
        }
        target->resize_node_entries(static_cast<std::int32_t>(face_count), false);
        for (std::uint32_t index = 0; index != static_cast<std::uint32_t>(face_count); ++index) {
            target->set_node_entry(static_cast<std::int32_t>(index), entries[index]);
        }
    } catch (std::exception const& exception) {
        log_warning("gltf_loader::convertMesh: '%s': cannot decode primitives: %s\n", mesh->name.c_str(), exception.what());
    }
}
}
