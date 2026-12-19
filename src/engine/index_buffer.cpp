#include "engine/index_buffer.hpp"

#include "engine/allege.hpp"
#include "engine/frame_statistics.hpp"
#include "engine/renderer.hpp"
#include "engine/shader.hpp"
#include "engine/vertex_buffer.hpp"

#include <cstdint>
#include <limits>

namespace engine {
namespace {
constexpr std::int32_t INDEX_BUFFER_MINIMUM_CAPACITY = 16;
}

void IndexBuffer::reallocate_indices(std::int32_t required_count) {
    auto const old_capacity = static_cast<std::int32_t>(indices.size());
    auto const grown_capacity = old_capacity * 4 / 3;
    auto const wanted_capacity = grown_capacity > required_count ? grown_capacity : required_count;
    auto const new_capacity = wanted_capacity > INDEX_BUFFER_MINIMUM_CAPACITY ? wanted_capacity : INDEX_BUFFER_MINIMUM_CAPACITY;
    indices.resize(static_cast<std::uint32_t>(new_capacity));
}

IndexBuffer::IndexBuffer(bool pooled) : pooled(pooled) {
    register_renderer_object();
}

void IndexBuffer::account_uploaded_size(std::int64_t size) {
    auto const previous = uploaded_size;
    if (previous == size) {
        return;
    }
    auto& total = index_buffer_memory;
    if (previous != 0) {
        total = total - previous;
    }
    if (size != 0) {
        total = total + size;
    }
    uploaded_size = size;
}

void IndexBuffer::push_back(std::uint16_t index) {
    auto const new_count = count + 1;
    ASSERT(new_count > 0 && new_count < std::numeric_limits<std::int32_t>::max());
    if (count >= static_cast<std::int32_t>(indices.size())) {
        grow(new_count);
    }
    indices[count] = index;
    count = new_count;
}

std::int32_t IndexBuffer::allocate_indices(std::int32_t requested) {
    std::int32_t first = -1;
    auto extends = false;
    find_free_range(free_ranges, requested, count, &first, &extends);
    if (!extends) {
        return first;
    }
    auto const required = static_cast<std::int32_t>(static_cast<std::uint32_t>(first) + static_cast<std::uint32_t>(requested));
    if (count == required) {
        return first;
    }
    if (static_cast<std::int32_t>(indices.size()) < required) {
        reallocate_indices(required);
    }
    count = required;
    return first;
}

void IndexBuffer::grow(std::int32_t new_count) {
    if (static_cast<std::int32_t>(indices.size()) >= new_count) {
        return;
    }
    reallocate_indices(new_count);
}

void IndexBuffer::resize(std::int32_t new_count) {
    if (count == new_count) {
        return;
    }
    if (static_cast<std::int32_t>(indices.size()) < new_count) {
        reallocate_indices(new_count);
    }
    count = new_count;
}

void IndexBuffer::reserve_additional(std::int32_t additional) {
    ASSERT(additional >= 0);
    if (additional == 0) {
        return;
    }
    auto const new_count = static_cast<std::int32_t>(static_cast<std::uint32_t>(count) + static_cast<std::uint32_t>(additional));
    ASSERT(static_cast<std::uint32_t>(new_count) < static_cast<std::uint32_t>(std::numeric_limits<std::int32_t>::max()));
    if (new_count <= static_cast<std::int32_t>(indices.size())) {
        return;
    }
    reallocate_indices(new_count);
}

void IndexBuffer::release_range(std::int32_t first, std::int32_t count) {
    append_released_range(free_ranges, first, count);
}
}
