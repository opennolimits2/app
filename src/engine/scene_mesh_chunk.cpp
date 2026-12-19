#include "engine/scene_mesh_chunk.hpp"

#include "engine/face_list.hpp"
#include "engine/material.hpp"
#include "engine/scene_weights_chunk.hpp"
#include "engine/standard_face.hpp"
#include "engine/standard_mesh.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <string>

namespace engine {
SceneMeshChunk::SceneMeshChunk(Model* new_model, StandardMesh* new_mesh) {
    model = IntrusivePointer<Model>::retained(new_model);
    mesh = IntrusivePointer<StandardMesh>::retained(new_mesh);
}

SceneMeshChunk::~SceneMeshChunk() = default;

void SceneMeshChunk::write(File* file) const {
    ChunkedFile::write_text(file, mesh->name.c_str());
    auto const vertex_count = mesh->get_vertex_count();
    ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(vertex_count));
    if (vertex_count >= 1) {
        for (std::uint32_t position = 0; position != static_cast<std::uint32_t>(vertex_count); ++position) {
            auto const& vertex = mesh->vertices[position];
            ChunkedFile::write_vector3(file, vertex.position);
            ChunkedFile::write_vector3(file, vertex.normal);
            ChunkedFile::write_float(file, vertex.texture_coordinates[0].x);
            ChunkedFile::write_float(file, vertex.texture_coordinates[0].y);
            ChunkedFile::write_float(file, vertex.texture_coordinates[1].x);
            ChunkedFile::write_float(file, vertex.texture_coordinates[1].y);
            ChunkedFile::write_uint32(file, vertex.color);
        }
    }
    auto const face_count = mesh->node_container()->face_count();
    ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(face_count));
    if (face_count < 1) {
        return;
    }
    for (std::int32_t position = 0; position != face_count; ++position) {
        auto const* const triangle = mesh->node_container()->face(position);
        ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(triangle->vertices[0]));
        ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(triangle->vertices[1]));
        ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(triangle->vertices[2]));
        ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(model->material_index(triangle->material.get()) + 1));
    }
}

void SceneMeshChunk::read(File* file) {
    auto* const scene = model.get();
    auto const material_count = static_cast<std::int32_t>(scene->material_count());
    std::string name;
    ChunkedFile::read_string(file, &name);
    mesh->set_name(name);
    auto const vertex_count = ChunkedFile::read_uint32(file);
    mesh->resize_vertices(static_cast<std::int32_t>(vertex_count), false);
    if (static_cast<std::int32_t>(vertex_count) >= 1) {
        for (std::uint32_t position = 0; position != vertex_count; ++position) {
            auto& vertex = mesh->vertices[position];
            vertex.position = ChunkedFile::read_vector3(file);
            vertex.normal = ChunkedFile::read_vector3(file);
            vertex.texture_coordinates[0].x = ChunkedFile::read_float(file);
            vertex.texture_coordinates[0].y = ChunkedFile::read_float(file);
            vertex.texture_coordinates[1].x = ChunkedFile::read_float(file);
            vertex.texture_coordinates[1].y = ChunkedFile::read_float(file);
            vertex.color = ChunkedFile::read_uint32(file);
        }
    }
    auto const face_count = ChunkedFile::read_uint32(file);
    mesh->resize_node_entries(static_cast<std::int32_t>(face_count), false);
    if (static_cast<std::int32_t>(face_count) < 1) {
        return;
    }
    for (std::int32_t position = 0; position != static_cast<std::int32_t>(face_count); ++position) {
        auto* const triangle = mesh->node_container()->face(position);
        triangle->vertices[0] = static_cast<std::int32_t>(ChunkedFile::read_uint32(file));
        triangle->vertices[1] = static_cast<std::int32_t>(ChunkedFile::read_uint32(file));
        triangle->vertices[2] = static_cast<std::int32_t>(ChunkedFile::read_uint32(file));
        auto const material_number = static_cast<std::int32_t>(ChunkedFile::read_uint32(file));
        if (material_number - 1 < 0 || material_number > material_count) {
            ChunkedFile::throw_invalid_data("Invalid material index");
        }
        RefObject* const material = scene->material_at(material_number - 1);
        triangle->material = IntrusivePointer<RefObject>::retained(material);
    }
}

ChunkedFileChunk* SceneMeshChunk::sub_chunk(File*, std::uint32_t index, ChunkedFileChunkOwner* owner) const {
    if (index != 0 || mesh == nullptr || mesh->skinning_weight_count == 0 || mesh->skinning_weights.empty()) {
        return owner->get();
    }
    *owner = std::make_unique<SceneWeightsChunk>(mesh.get());
    return owner->get();
}
}
