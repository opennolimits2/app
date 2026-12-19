#include "nolimits/final_render_resources.hpp"

#include "engine/allege.hpp"
#include "engine/material.hpp"
#include "nolimits/creation_mesh.hpp"
#include "nolimits/creation_mesh_template.hpp"
#include "nolimits/final_render_model_materials.hpp"
#include "engine/standard_mesh.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {

namespace {

constexpr std::uint32_t box_mapping_material_flag = 0x80000;

}

void apply_box_texture_mapping_to_material(engine::MeshBase* mesh, engine::RefObject* material, TextureMappingOptions const& options) {
    auto* const editable = static_cast<engine::EditableMesh*>(mesh);
    auto const count = mesh->node_container()->face_count();
    std::int32_t matching = 0;
    for (std::int32_t index = 0; index != count; ++index) {
        if (mesh->node_container()->face(index)->material.get() == material) {
            ++matching;
        }
    }
    if (matching == 0) {
        return;
    }
    std::vector<engine::StandardFace> selected;
    selected.reserve(static_cast<std::uint32_t>(matching));
    auto const total = mesh->node_container()->face_count();
    if (total >= 1) {
        for (auto position = total + 1; position > 1; --position) {
            auto const index = position - 2;
            auto* const face = mesh->node_container()->face(index);
            if (face->material.get() != material) {
                continue;
            }
            selected.push_back(*face);
            editable->remove_node_entry(index, true);
        }
    }
    auto polygons = build_template_polygons(&selected);
    if (polygons) {
        std::vector<engine::Vertex> vertices;
        std::vector<engine::StandardFace> faces;
        std::vector<engine::IntrusivePointer<engine::Material>> materials;
        build_template_geometry(polygons.get(), mesh, &vertices, &faces, &materials, options);
        polygons.reset();
        auto const vertex_offset = mesh->get_vertex_count();
        auto const vertex_count = vertices.size();
        ASSERT(vertex_count + static_cast<std::size_t>(static_cast<std::int64_t>(vertex_offset)) < std::size_t(INT32_MAX));
        editable->resize_vertices(vertex_offset + static_cast<std::int32_t>(vertex_count), true);
        auto face_vertex = vertex_offset;
        for (std::size_t index = 0; index != vertex_count; ++index) {
            editable->set_vertex(face_vertex, vertices[index]);
            ++face_vertex;
        }
        auto const face_offset = mesh->node_container()->face_count();
        auto const face_count = faces.size();
        ASSERT(face_count + static_cast<std::size_t>(static_cast<std::int64_t>(face_offset)) < std::size_t(INT32_MAX));
        editable->resize_node_entries(face_offset + static_cast<std::int32_t>(face_count), true);
        auto slot = face_offset;
        for (std::size_t index = 0; index != face_count; ++index) {
            auto* const face = mesh->node_container()->face(slot);
            face->material = faces[index].material;
            face->vertices[0] = faces[index].vertices[0] + vertex_offset;
            face->vertices[1] = faces[index].vertices[1] + vertex_offset;
            face->vertices[2] = faces[index].vertices[2] + vertex_offset;
            ++slot;
        }
    }
    selected.clear();
    editable->remove_unreferenced_vertices();
}

void apply_box_texture_mapping(engine::MeshBase* mesh, TextureMappingOptions const& options) {
    std::vector<engine::IntrusivePointer<engine::RefObject>> retained;
    auto const count = mesh->node_container()->face_count();
    for (std::int32_t index = 0; index != count; ++index) {
        auto* const face = mesh->node_container()->face(index);
        if (face == nullptr) {
            continue;
        }
        auto* const material = face->material.get();
        if (material == nullptr) {
            continue;
        }
        auto found = false;
        for (auto const& known : retained) {
            if (known.get() == material) {
                found = true;
                break;
            }
        }
        if (found) {
            continue;
        }
        retained.push_back(engine::IntrusivePointer<engine::RefObject>::retained(material));
    }
    for (auto const& entry : retained) {
        auto const* const material = static_cast<engine::Material const*>(entry.get());
        if ((material->flags & box_mapping_material_flag) != 0 || is_automatic_material_name(material->name)) {
            apply_box_texture_mapping_to_material(mesh, entry.get(), options);
        }
    }
}

}
