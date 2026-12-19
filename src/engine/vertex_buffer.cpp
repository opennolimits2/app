#include "engine/vertex_buffer.hpp"

#include "engine/allege.hpp"
#include "engine/frame_statistics.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_static_flags.hpp"
#include "engine/shader.hpp"
#include "engine/vertex_buffer_writer.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace engine {
namespace {
constexpr std::int32_t NO_INDEX = -1;
constexpr std::uint64_t MAXIMUM_VERTEX_SIZE = 0x10000;
constexpr std::array<std::uint64_t, 5> FORMAT_SIZES = {4, 8, 12, 16, 4};
constexpr VertexWriterMode reuse_range_mode = VertexWriterMode::write;
constexpr VertexWriterMode extend_buffer_mode = VertexWriterMode::write | VertexWriterMode::resize;
constexpr auto position_dependent_flags = ShaderFlag::sorted | ShaderFlag::position_dependent;
constexpr std::uint64_t POOLED_BUFFER_BYTE_LIMIT = 0x200000;

void erase_range(std::vector<VertexRange>& ranges, std::size_t index) {
    ranges[index] = ranges.back();
    ranges.pop_back();
}
}

void append_released_range(std::vector<VertexRange>& ranges, std::int32_t first, std::int32_t count) {
    ranges.emplace_back(VertexRange{.first = first, .count = count});
    auto size = ranges.size();
    if (size < 2) {
        return;
    }
    for (std::size_t index = 0; index != size - 1;) {
        auto* const base = ranges.data();
        auto const range = base[index];
        auto merged = false;
        for (std::size_t other = index + 1; other < size; ++other) {
            auto const candidate = base[other];
            if (candidate.first == range.first + range.count) {
                base[index].count = candidate.count + range.count;
            } else if (range.first == candidate.first + candidate.count) {
                base[index] = {.first = candidate.first, .count = candidate.count + range.count};
            } else {
                continue;
            }
            erase_range(ranges, other);
            merged = true;
            break;
        }
        if (!merged) {
            ++index;
            continue;
        }
        --size;
        if (size <= 1) {
            return;
        }
        index = 0;
    }
}

bool VertexBuffer::is_entirely_free() const {
    if (vertex_count == 0) {
        return true;
    }
    if (free_ranges.size() != 1) {
        return false;
    }
    return free_ranges.front().first == 0 && free_ranges.front().count == vertex_count;
}

void VertexBuffer::release_range(std::int32_t first, std::int32_t count) {
    append_released_range(free_ranges, first, count);
}

VertexBufferUsage shader_vertex_buffer_usage(ShaderFlag const* shader_flags) {
    auto const flags = *shader_flags;
    auto const retains_vertices = RendererStaticFlags::instance().frame_logging_supported || has_flag(flags, position_dependent_flags);
    auto const usage = has_flag(flags, ShaderFlag::compact_vertices) ? VertexBufferUsage::dynamic_draw : VertexBufferUsage::static_draw;
    return with_flag(usage, VertexBufferUsage::retain_vertices, retains_vertices);
}

void IndexBuffer::find_free_range(std::vector<VertexRange>& ranges, std::int32_t count, std::int32_t total, std::int32_t* first, bool* extends) {
    *extends = false;
    if (ranges.empty()) {
        *extends = true;
        *first = total;
        return;
    }
    std::int32_t best_count = 0;
    std::int64_t best = NO_INDEX;
    std::int64_t tail = NO_INDEX;
    std::int64_t index = 0;
    for (auto const& range : ranges) {
        auto const size = range.count;
        if (size >= count && (best == NO_INDEX || size < best_count)) {
            best_count = size;
            best = index;
            if (size == count) {
                break;
            }
        }
        if (range.first + size == total) {
            tail = index;
        }
        ++index;
    }
    if (best == NO_INDEX) {
        *extends = true;
        if (tail == NO_INDEX) {
            *first = total;
            return;
        }
        *first = ranges[static_cast<std::size_t>(tail)].first;
        erase_range(ranges, static_cast<std::size_t>(tail));
        return;
    }
    auto& range = ranges[static_cast<std::size_t>(best)];
    *first = range.first;
    auto const remainder = range.count - count;
    if (remainder != 0) {
        range = {.first = range.first + count, .count = remainder};
        return;
    }
    erase_range(ranges, static_cast<std::size_t>(best));
}

std::int32_t vertex_range_growth(std::vector<VertexRange> const& ranges, std::int32_t count, std::int32_t vertex_count) {
    auto* const end = ranges.data() + ranges.size();
    auto* tail = end;
    auto found = false;
    std::int32_t best_remainder = 0;
    for (auto* range = ranges.data(); range != end; ++range) {
        auto const remainder = range->count - count;
        if (remainder >= 0 && (!found || remainder < best_remainder)) {
            if (remainder == 0) {
                return 0;
            }
            found = true;
            best_remainder = remainder;
        }
        if (range->count + range->first == vertex_count) {
            tail = range;
        }
    }
    if (found) {
        return -best_remainder;
    }
    if (tail == end) {
        return count;
    }
    return count - tail->count;
}

VertexBuffer::VertexBuffer(VertexFormat const* source_format, VertexBufferUsage const* usage_flags) : format(*source_format), usage(*usage_flags) {
    std::uint64_t total = 0;
    for (std::size_t array = 0; array < VertexBufferWriter::array_count; ++array) {
        array_offsets[array] = static_cast<std::uint16_t>(total);
        auto const format_code = static_cast<std::uint8_t>(static_cast<std::uint8_t>(source_format->array_formats[array]) - 1);
        if (format_code <= 4) {
            total += FORMAT_SIZES[format_code];
        }
    }
    ASSERT(total < MAXIMUM_VERTEX_SIZE);
    stride = static_cast<std::uint16_t>(total);
    register_renderer_object();
    if (has_flag(usage, VertexBufferUsage::purge_pool)) {
        auto& buffers = pooled_vertex_buffers();
        for (auto index = buffers.size(); index != 0;) {
            --index;
            if (!buffers[index].expired()) {
                continue;
            }
            if (index + 1 != buffers.size()) {
                buffers[index] = std::move(buffers.back());
            }
            buffers.pop_back();
        }
    }
}

VertexBuffer::~VertexBuffer() {
    vertices = {};
    set_memory_size(0);
    unregister_renderer_object();
}

void VertexBuffer::resize_storage(std::int32_t count, bool discard) {
    if (vertex_count == count) {
        return;
    }
    auto const needed = static_cast<std::uint64_t>(static_cast<std::int64_t>(count) * stride);
    auto const capacity = static_cast<std::uint64_t>(vertices.size());
    if (needed > capacity) {
        auto const grown = static_cast<std::uint64_t>(static_cast<double>(capacity) * 1.25);
        auto const new_capacity = needed > grown ? needed : grown;
        if (discard) {
            vertices.assign(new_capacity, {});
        } else {
            vertices.resize(new_capacity);
        }
    }
    vertex_count = count;
}

void VertexBuffer::set_memory_size(std::uint64_t size) {
    if (memory_size == size) {
        return;
    }
    auto& total = vertex_buffer_memory;
    if (memory_size != 0) {
        total -= static_cast<std::int64_t>(memory_size);
    }
    if (size != 0) {
        total += static_cast<std::int64_t>(size);
    }
    memory_size = size;
}

VertexBufferWriter VertexBuffer::reopen_writer(RendererContext* context, bool dynamic) {
    auto const mode = dynamic ? reuse_range_mode | VertexWriterMode::discard : reuse_range_mode;
    return open_writer(context, &mode, 0);
}

VertexBufferWriter VertexBuffer::allocate_vertices(RendererContext* context, std::int32_t count, std::int32_t* first_index) {
    auto first = vertex_count;
    std::int32_t best = NO_INDEX;
    std::int32_t tail = NO_INDEX;
    std::int32_t best_size = 0;
    std::int32_t index = 0;
    for (auto const& range : free_ranges) {
        auto const size = range.count;
        if (size >= count) {
            if (best == NO_INDEX || size < best_size) {
                best_size = size;
                best = index;
            }
            if (size == count) {
                best = index;
                break;
            }
        }
        if (range.first + size == vertex_count) {
            tail = index;
        }
        ++index;
    }
    if (best != NO_INDEX) {
        auto& range = free_ranges[static_cast<std::size_t>(best)];
        first = range.first;
        auto const remaining = range.count - count;
        if (remaining != 0) {
            range = {.first = first + count, .count = remaining};
        } else {
            erase_range(free_ranges, static_cast<std::size_t>(best));
        }
        auto const mode = reuse_range_mode;
        auto writer = open_writer(context, &mode, 0);
        *first_index = first;
        return writer;
    }
    if (tail != NO_INDEX) {
        first = free_ranges[static_cast<std::size_t>(tail)].first;
        erase_range(free_ranges, static_cast<std::size_t>(tail));
    }
    auto const mode = extend_buffer_mode;
    auto writer = open_writer(context, &mode, first + count);
    *first_index = first;
    return writer;
}

std::shared_ptr<VertexBuffer> create_pooled_vertex_buffer(std::shared_ptr<Shader> const& shader, std::uint16_t maximum_vertices, std::uint64_t) {
    std::shared_ptr<VertexBuffer> result;
    auto const& format = shader->setup.vertex_format;
    auto const vertex_size = format.vertex_size();
    auto const buffer_limit = vertex_size == 0 ? 0 : POOLED_BUFFER_BYTE_LIMIT / vertex_size;
    auto const limit = std::min<std::uint64_t>(buffer_limit, UINT16_MAX);
    auto const usage = shader_vertex_buffer_usage(&shader->setup.flags) | VertexBufferUsage::purge_pool;
    auto const requested = static_cast<std::int32_t>(maximum_vertices);
    auto best = requested;
    auto& pool = pooled_vertex_buffers();
    for (auto entry = pool.begin(); entry != pool.end(); ++entry) {
        auto const candidate = entry->lock();
        if (!candidate) {
            continue;
        }
        auto const owner = lock_pooled_buffer_owner(*candidate);
        if (shader.get() != owner.get()) {
            continue;
        }
        if (!candidate->format.equals(format) || candidate->usage != usage) {
            continue;
        }
        auto const growth = vertex_range_growth(candidate->free_ranges, requested, candidate->vertex_count);
        if (growth >= 1) {
            auto const new_total = static_cast<std::uint64_t>(static_cast<std::int64_t>(candidate->vertex_count) + growth);
            auto const fits = limit >= static_cast<std::uint64_t>(requested) ? limit >= new_total : (static_cast<std::uint32_t>(new_total) >> 16) == 0;
            if (!fits || growth > best) {
                continue;
            }
            result = candidate;
            best = growth;
            continue;
        }
        if (growth < 0) {
            if (best > 0 || growth > best) {
                result = candidate;
                best = growth;
            }
            continue;
        }
        result = candidate;
        break;
    }
    if (result != nullptr) {
        return result;
    }
    result = Renderer::instance()->create_shader_vertex_buffer(&format, &usage);
    result->shader = shader;
    pool.emplace_back(result);
    return result;
}

std::vector<std::weak_ptr<VertexBuffer>>& pooled_vertex_buffers() {
    static std::vector<std::weak_ptr<VertexBuffer>> buffers;
    return buffers;
}
}
