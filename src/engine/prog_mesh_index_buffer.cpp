#include "engine/prog_mesh_index_buffer.hpp"

#include "engine/allege.hpp"
#include "engine/engine_initialization.hpp"
#include "engine/index_buffer.hpp"
#include "engine/prog_mesh_object.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context_acquisition.hpp"
#include "engine/shader.hpp"
#include "engine/tri_list_opt/terrain_triangle_order.hpp"
#include "engine/vertex_buffer.hpp"
#include "engine/vertex_input_layout.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace engine {

ProgMeshIndexBuffer::ProgMeshIndexBuffer(std::shared_ptr<Shader> const& shader, std::shared_ptr<VertexBuffer> const& vertex_buffer,
                                         ProgMeshSubObject const& sub_object) {
    {
        RendererContextAcquisition const acquisition(Renderer::instance());
        std::uint64_t total = 0;
        for (auto const& face : sub_object.faces) {
            total = face.removed ? total : total + 3;
        }
        if (total == 0) {
            return;
        }
        ASSERT(total < std::uint64_t(INT32_MAX));
        layout = shader.get()->find_or_create_vertex_input_layout(vertex_buffer, 0);
        auto pooled = create_pooled_index_buffer(std::shared_ptr<Shader>(shader), static_cast<std::int32_t>(total), 0);
        auto const cache_size = EngineInitParameters::instance().vertex_cache_size;
        std::int32_t first = 0;
        if (cache_size >= 1) {
            std::vector<std::int32_t> staged_indices(total);
            std::size_t staged_position = 0;
            for (auto const& face : sub_object.faces) {
                if (face.removed) {
                    continue;
                }
                staged_indices[staged_position] = face.vertices[0];
                staged_indices[staged_position + 1] = face.vertices[1];
                staged_indices[staged_position + 2] = face.vertices[2];
                staged_position += 3;
            }
            tri_list_opt::optimize_terrain_triangle_order(cache_size, staged_indices, "Progmesh");
            pooled->lock();
            first = pooled->allocate_indices(static_cast<std::int32_t>(total));
            for (std::size_t position = 0; position != total; ++position) {
                auto const destination = static_cast<std::int32_t>(static_cast<std::uint32_t>(first) + static_cast<std::uint32_t>(position));
                pooled->indices[destination] = static_cast<std::uint16_t>(staged_indices[position]);
            }
            pooled->unlock();
        } else {
            pooled->lock();
            first = pooled->allocate_indices(static_cast<std::int32_t>(total));
            auto position = first;
            for (auto const& face : sub_object.faces) {
                if (face.removed) {
                    continue;
                }
                auto* const destination = pooled->indices.data() + position;
                destination[0] = face.vertices[0];
                destination[1] = face.vertices[1];
                destination[2] = face.vertices[2];
                position += 3;
            }
            pooled->unlock();
        }
        index_slice = {.buffer = pooled.get(),
                       .count = static_cast<std::uint32_t>(total),
                       .first = static_cast<std::uint32_t>(first)};
        owner = std::move(pooled);
    }
}

ProgMeshIndexBuffer::~ProgMeshIndexBuffer() {
    layout.reset();
    if (owner.get() != nullptr) {
        owner->release_range(static_cast<std::int32_t>(index_slice.first), static_cast<std::int32_t>(index_slice.count));
    }
}

}
