#pragma once

#include "engine/flags.hpp"
#include "engine/matrix.hpp"
#include "engine/shader_flag.hpp"
#include "engine/tangent_space.hpp"
#include "engine/vector.hpp"
#include "engine/vertex_buffer_writer.hpp"
#include "engine/vertex_format.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {

struct RendererContext;
struct Shader;
struct MeshBase;
struct VertexInputLayout;

enum class VertexBufferUsage : std::uint8_t {
    dynamic_draw = 0x2,
    static_draw = 0x4,
    retain_vertices = 0x8,
    purge_pool = 0x10,
};

enum class VertexWriterMode : std::uint8_t {
    write = 0x2,
    resize = 0x4,
    discard = 0x8,
};
}

template <>
inline constexpr bool is_flag_enum<engine::VertexBufferUsage> = true;

template <>
inline constexpr bool is_flag_enum<engine::VertexWriterMode> = true;

namespace engine {

struct VertexConversionRecord {
    std::int32_t vertex_index;
    Vector3<float> position;
};

struct VertexConversionElement {
    std::vector<VertexConversionRecord> records;
    Vector3<float> position;
    Vector3<float> normal;
};

struct VertexRange {
    std::int32_t first;
    std::int32_t count;
};

struct VertexBuffer {
    VertexFormat format;
    VertexBufferUsage usage;
    std::uint8_t lock_flags = 0;
    bool upload_pending = false;
    std::uint16_t stride = 0;
    std::int32_t vertex_count = 0;
    std::vector<std::byte> vertices;
    std::array<std::uint16_t, 0x20> array_offsets = {};
    std::vector<VertexRange> free_ranges;
    std::weak_ptr<Shader> shader;
    std::uint64_t memory_size = 0;

    VertexBuffer(VertexFormat const* source_format, VertexBufferUsage const* usage_flags);
    virtual ~VertexBuffer();
    virtual void upload() = 0;
    virtual void commit_vertices(RendererContext* context, VertexBufferWriter* writer) = 0;
    virtual VertexBufferWriter open_writer(RendererContext* context, VertexWriterMode const* mode, std::int32_t total_count) = 0;

    VertexBufferWriter reopen_writer(RendererContext* context, bool dynamic);
    VertexBufferWriter allocate_vertices(RendererContext* context, std::int32_t count, std::int32_t* first_index);
    void release_range(std::int32_t first, std::int32_t count);
    bool is_entirely_free() const;
    void set_memory_size(std::uint64_t size);
    void resize_storage(std::int32_t count, bool discard);
};

void append_released_range(std::vector<VertexRange>& ranges, std::int32_t first, std::int32_t count);

void pack_normalized_bytes(std::int32_t count, float const* source, std::uint8_t* destination);
void unpack_normalized_bytes(std::int32_t count, std::uint8_t const* source, float* destination);
VertexBufferUsage shader_vertex_buffer_usage(ShaderFlag const* shader_flags);

std::int32_t vertex_range_growth(std::vector<VertexRange> const& ranges, std::int32_t count, std::int32_t vertex_count);
std::vector<std::weak_ptr<VertexBuffer>>& pooled_vertex_buffers();

template <typename Buffer>
std::shared_ptr<Shader> lock_pooled_buffer_owner(Buffer& candidate) {
    auto owner = candidate.shader.lock();
    if (!owner) {
        candidate.shader.reset();
    }
    return owner;
}
std::shared_ptr<VertexBuffer> create_pooled_vertex_buffer(std::shared_ptr<Shader> const& shader, std::uint16_t maximum_vertices, std::uint64_t unused_pool_selector);

}
