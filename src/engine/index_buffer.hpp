#pragma once

#include "engine/vertex_buffer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {

struct RendererContext;
struct Shader;

struct IndexBuffer {
    explicit IndexBuffer(bool pooled);
    virtual ~IndexBuffer();
    virtual void lock() = 0;
    virtual void unlock() = 0;
    virtual void upload_if_pending() = 0;

    std::vector<std::uint16_t> indices;
    std::int32_t count = 0;
    bool upload_pending = false;
    bool pooled;
    bool locked = false;
    std::vector<VertexRange> free_ranges;
    std::int64_t uploaded_size = 0;
    std::weak_ptr<Shader> shader;

    void reserve_additional(std::int32_t additional);
    void grow(std::int32_t new_count);
    void resize(std::int32_t new_count);
    void push_back(std::uint16_t index);
    std::int32_t allocate_indices(std::int32_t count);
    void release_range(std::int32_t first, std::int32_t count);
    void account_uploaded_size(std::int64_t size);
    void reallocate_indices(std::int32_t required_count);

private:
    static void find_free_range(std::vector<VertexRange>& ranges, std::int32_t count, std::int32_t total, std::int32_t* first, bool* extends);
};

std::array<std::vector<std::weak_ptr<IndexBuffer>>, 6>& pooled_index_buffers();
std::shared_ptr<IndexBuffer> create_pooled_index_buffer(std::shared_ptr<Shader> shader, std::int32_t index_count, std::uint32_t pool_selector);

}
