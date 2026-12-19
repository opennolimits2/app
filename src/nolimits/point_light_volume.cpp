#include "nolimits/point_light_volume.hpp"

#include "engine/allege.hpp"
#include "engine/index_buffer.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/renderer_context_lock.hpp"
#include "engine/shader.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/vertex_buffer.hpp"
#include "engine/vertex_buffer_writer.hpp"
#include "engine/vertex_conversion_scratch.hpp"
#include "nolimits/main.hpp"
#include "nolimits/renderer_objects.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>

namespace nolimits {
namespace {
constexpr std::int32_t CUBE_CORNER_COUNT = 8;
constexpr std::int32_t CUBE_INDEX_COUNT = 36;
constexpr std::array<std::uint8_t, CUBE_INDEX_COUNT> INSIDE_CUBE_INDICES = {2, 3, 7, 2, 7, 6, 3, 1, 5, 3, 5, 7, 7, 5, 4, 7, 4, 6,
                                                                            2, 0, 1, 2, 1, 3, 6, 4, 0, 6, 0, 2, 1, 0, 4, 1, 4, 5};
constexpr std::array<std::uint8_t, CUBE_INDEX_COUNT> OUTSIDE_CUBE_INDICES = {2, 6, 7, 2, 7, 3, 3, 7, 5, 3, 5, 1, 7, 6, 4, 7, 4, 5,
                                                                             2, 3, 1, 2, 1, 0, 6, 2, 0, 6, 0, 4, 1, 5, 4, 1, 4, 0};
constexpr std::array<std::uint8_t, CUBE_INDEX_COUNT> INSIDE_FRUSTUM_INDICES = {2, 6, 7, 2, 7, 3, 7, 5, 1, 7, 1, 3, 6, 4, 5, 6, 5, 7,
                                                                               3, 1, 0, 3, 0, 2, 2, 0, 4, 2, 4, 6, 4, 0, 1, 4, 1, 5};
constexpr std::array<std::uint8_t, CUBE_INDEX_COUNT> OUTSIDE_FRUSTUM_INDICES = {3, 7, 6, 3, 6, 2, 3, 1, 5, 3, 5, 7, 7, 5, 4, 7, 4, 6,
                                                                                2, 0, 1, 2, 1, 3, 6, 4, 0, 6, 0, 2, 5, 1, 0, 5, 0, 4};

struct ContextAcquisition {
    engine::RendererContextLock lock;

    ContextAcquisition() : lock(engine::Renderer::instance()) {}
};
}

void PointLightVolume::build(std::shared_ptr<engine::Shader> const* source_shader, bool inside) {
    std::array<engine::Vector3<float>, CUBE_CORNER_COUNT> corners;
    for (std::int32_t corner = 0; corner < CUBE_CORNER_COUNT; ++corner) {
        corners[static_cast<std::size_t>(corner)] = {
            .x = (corner & 1) != 0 ? 1.0f : -1.0f,
            .y = (corner & 2) != 0 ? 1.0f : -1.0f,
            .z = corner < 4 ? -1.0f : 1.0f,
        };
    }
    upload(source_shader, corners, inside ? INSIDE_CUBE_INDICES : OUTSIDE_CUBE_INDICES);
}

void PointLightVolume::build_frustum(std::shared_ptr<engine::Shader> const* source_shader, bool inside) {
    std::array<engine::Vector3<float>, CUBE_CORNER_COUNT> corners;
    for (std::int32_t corner = 0; corner < CUBE_CORNER_COUNT; ++corner) {
        corners[static_cast<std::size_t>(corner)] = {.x = static_cast<float>(corner)};
    }
    upload(source_shader, corners, inside ? INSIDE_FRUSTUM_INDICES : OUTSIDE_FRUSTUM_INDICES);
}

void PointLightVolume::upload(std::shared_ptr<engine::Shader> const* source_shader, std::array<engine::Vector3<float>, 8> const& corners,
                              std::array<std::uint8_t, 36> const& cube_indices) {
    ASSERT(*source_shader != nullptr);
    shader = *source_shader;
    ContextAcquisition acquisition;
    auto* const context = acquisition.lock.context;
    auto mesh = engine::create_standard_mesh();
    mesh->resize_vertices(CUBE_CORNER_COUNT, false);
    mesh->clear_vertices();
    for (std::int32_t corner = 0; corner < CUBE_CORNER_COUNT; ++corner) {
        mesh->vertices[corner].position = corners[static_cast<std::size_t>(corner)];
    }
    vertex_buffer = shader->create_vertex_buffer();
    auto vertex_buffer_copy = vertex_buffer;
    std::int32_t first_vertex = 0;
    auto writer = vertex_buffer_copy->allocate_vertices(context, CUBE_CORNER_COUNT, &first_vertex);
    {
        engine::VertexConversionScratch scratch;
        for (std::int32_t corner = 0; corner < CUBE_CORNER_COUNT; ++corner) {
            shader->setup.vertex_elements.write_vertex_attributes(mesh.get(), &scratch, &writer, corner, first_vertex + corner,
                                          nullptr, nullptr, nullptr, 0);
        }
    }
    vertex_buffer_copy->commit_vertices(context, &writer);
    owned_index_buffer = engine::Renderer::instance()->create_index_buffer(false);
    auto* const buffer = owned_index_buffer.get();
    buffer->lock();
    auto const old_count = buffer->count;
    buffer->reserve_additional(CUBE_INDEX_COUNT);
    for (auto const cube_index : cube_indices) {
        buffer->push_back(static_cast<std::uint16_t>(first_vertex + cube_index));
    }
    buffer->unlock();
    input_layout = shader->find_or_create_vertex_input_layout(vertex_buffer_copy, 0);
    index_slice = {.buffer = buffer,
                   .count = static_cast<std::uint32_t>(buffer->count - old_count),
                   .first = static_cast<std::uint32_t>(old_count)};
}

void PointLightVolume::clear() {
    input_layout.reset();
    index_slice = {};
    owned_index_buffer.reset();
    vertex_buffer.reset();
    shader.reset();
}
}
