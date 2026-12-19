#include "engine/prog_mesh_sub_object_chunk.hpp"

#include "engine/allege.hpp"
#include "engine/chunked_file.hpp"
#include "engine/job_state.hpp"
#include "engine/material.hpp"
#include "engine/model.hpp"
#include "engine/prog_mesh_object.hpp"
#include "engine/render_object.hpp"
#include "engine/render_object_buffer_node.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/renderer_context_acquisition.hpp"
#include "engine/renderer_context_lock.hpp"
#include "engine/shader.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/vertex_buffer.hpp"
#include "engine/vertex_buffer_writer.hpp"
#include "engine/vertex_conversion_scratch.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>

namespace engine {
ProgMeshSubObjectChunk::ProgMeshSubObjectChunk(JobState* new_job_state, ProgMeshObject* new_object, ProgMeshGroup* new_group) {
    job_state = new_job_state;
    object = new_object;
    group = new_group;
}

ProgMeshSubObjectChunk::~ProgMeshSubObjectChunk() {

}

std::uint32_t ProgMeshSubObjectChunk::identifier() const {
    return 0x504d534f;
}

void ProgMeshSubObjectChunk::write(File* file) const {
    auto* const model = object->model.get();
    ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(model->mesh_index(group->mesh) + 1));
    auto const list_count = group->sub_objects.size();
    ASSERT(list_count < INT32_MAX);
    ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(list_count));
    if (static_cast<std::uint32_t>(list_count) == 0) {
        return;
    }
    for (std::size_t list_position = 0; list_position != list_count; ++list_position) {
        auto* const sub_object = group->sub_objects[list_position];
        ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(model->material_index(sub_object->material.get()) + 1));
        auto const point_count = sub_object->source_points.size();
        ASSERT(point_count <= UINT16_MAX);
        ChunkedFile::write_uint16(file, static_cast<std::uint16_t>(point_count));
        for (auto const point : sub_object->source_points) {
            ChunkedFile::write_uint32(file, point);
        }
        auto const face_count = sub_object->faces.size();
        ASSERT(face_count < std::size_t(INT32_MAX));
        ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(face_count));
        if (static_cast<std::uint32_t>(face_count) != 0) {
            for (std::size_t face_position = 0; face_position != face_count; ++face_position) {
                auto const& face = sub_object->faces[face_position];
                for (auto const vertex : face.vertices) {
                    ChunkedFile::write_uint16(file, static_cast<std::uint16_t>(vertex - sub_object->base_vertex));
                }
            }
        }
    }
}

void ProgMeshSubObjectChunk::read(File* file) {
    auto* const owner_object = object;
    auto const creation_shader_flags = owner_object->creation_shader_flags;
    RendererContextAcquisition const acquisition(Renderer::instance());
    auto* const context = acquisition.lock.context;
    auto* const model = owner_object->model.get();
    auto const mesh_value = static_cast<std::int32_t>(ChunkedFile::read_uint32(file));
    if (mesh_value < 1 || mesh_value > static_cast<std::int32_t>(model->mesh_count())) {
        ChunkedFile::throw_cannot_read_data_message("Invalid mesh index");
    }
    auto mesh = model->mesh_reference(static_cast<std::int32_t>(static_cast<std::uint32_t>(mesh_value) - 1));
    if (mesh.get() == nullptr) {
        ChunkedFile::throw_invalid_data("Mesh is nullptr");
    }
    auto const creation_flags = model->mesh_has_scaling(mesh.get()) ? creation_shader_flags | ShaderFlag::scaled : creation_shader_flags;
    auto group_guard = std::make_unique<ProgMeshGroup>(ProgMeshGroup{.object = owner_object, .mesh = mesh.get()});
    auto* const new_group = group_guard.get();
    owner_object->groups.push_back(std::move(group_guard));
    auto const sub_object_total = static_cast<std::int32_t>(ChunkedFile::read_uint32(file));
    if (sub_object_total < 1) {
        return;
    }
    for (std::int32_t sub_object_position = 0; sub_object_position != sub_object_total; ++sub_object_position) {
        auto const material_value = static_cast<std::int32_t>(ChunkedFile::read_uint32(file));
        if (material_value < 1 || material_value > static_cast<std::int32_t>(model->material_count())) {
            ChunkedFile::throw_cannot_read_data_message("Invalid mat index");
        }
        auto material = model->material_reference(static_cast<std::int32_t>(static_cast<std::uint32_t>(material_value) - 1));
        auto sub_object_guard = std::make_unique<ProgMeshSubObject>(material.get(), mesh.get());
        auto* const sub_object = sub_object_guard.get();
        auto shader_flags = creation_flags;
        auto shader = create_material_shader(*job_state, static_cast<Material*>(material.get()), model->source_path, nullptr,
                                             &shader_flags, 0);
        ASSERT(shader != nullptr);
        material.reset();
        auto const vertex_total = ChunkedFile::read_uint16(file);
        if (vertex_total == 0) {
            ChunkedFile::throw_cannot_read_data_message("Invalid vertex count (0)");
        }
        std::shared_ptr<VertexBuffer> vertex_buffer;
        {
            std::shared_ptr<Shader> const shader_argument = shader;
            vertex_buffer = create_pooled_vertex_buffer(shader_argument, vertex_total, 0);
        }
        ASSERT(vertex_buffer != nullptr);
        std::int32_t first_vertex = 0;
        auto writer = vertex_buffer->allocate_vertices(context, vertex_total, &first_vertex);
        sub_object->base_vertex = static_cast<std::uint16_t>(first_vertex);
        {
            VertexConversionScratch scratch;
            auto const loop_total = vertex_total > 1 ? static_cast<std::uint32_t>(vertex_total) : 1u;
            for (std::uint32_t vertex_position = 0; vertex_position != loop_total; ++vertex_position) {
                auto const point = static_cast<std::int32_t>(ChunkedFile::read_uint32(file));
                if (point < 0) {
                    ChunkedFile::throw_cannot_read_data_message("Invalid point index");
                }
                auto const point_count = mesh->get_vertex_count();
                if (point >= point_count) {
                    ChunkedFile::throw_cannot_read_data_message("Invalid point index");
                }
                shader->setup.vertex_elements.write_vertex_attributes(mesh.get(), &scratch, &writer, point,
                                        first_vertex + static_cast<std::int32_t>(vertex_position), nullptr, nullptr, nullptr, 0);
                sub_object->source_points.push_back(static_cast<std::uint32_t>(point));
            }
        }
        vertex_buffer->commit_vertices(context, &writer);
        sub_object->source = std::make_unique<RenderObjectListNode>(vertex_buffer, shader.get());
        sub_object->buffer_node.assign_buffers(vertex_buffer, first_vertex, vertex_total, std::shared_ptr<IndexBuffer>(), 0, 0);
        vertex_buffer.reset();
        shader.reset();
        auto const face_value = static_cast<std::int32_t>(ChunkedFile::read_uint32(file));
        auto const face_total = static_cast<std::size_t>(static_cast<std::int64_t>(face_value));
        auto& faces = sub_object->faces;
        auto const current_face_count = faces.size();
        if (current_face_count != face_total) {
            faces.resize(face_total);
        }
        if (face_value >= 1) {
            for (std::int32_t face_position = 0; face_position != face_value; ++face_position) {
                auto* const face = faces.data() + face_position;
                for (std::size_t corner = 0; corner != 3; ++corner) {
                    auto const local_vertex = ChunkedFile::read_uint16(file);
                    face->vertices[corner] = local_vertex;
                    if (local_vertex >= sub_object->source_points.size()) {
                        ChunkedFile::throw_cannot_read_data_message("Invalid render index");
                    }
                    face->source_points[corner] = sub_object->source_points[local_vertex];
                    face->vertices[corner] = static_cast<std::uint16_t>(local_vertex + static_cast<std::uint16_t>(first_vertex));
                }
                face->removed = false;
            }
        }
        new_group->sub_objects.push_back(sub_object);
        owner_object->sub_objects.push_back(std::move(sub_object_guard));
    }
}
}
