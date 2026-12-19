#include "engine/index_buffer.hpp"
#include "engine/renderer.hpp"
#include "engine/shader.hpp"
#include "engine/vertex_buffer.hpp"
#include "engine/weak_pointer_list.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
namespace {
constexpr std::uint32_t POOLED_INDEX_LIMIT_CEILING = 0x100000;
constexpr std::uint32_t POOLED_INDEX_LIMIT_FLOOR = 0x8000;
constexpr std::uint32_t POOL_COUNT = 6;

}

std::shared_ptr<IndexBuffer> create_pooled_index_buffer(std::shared_ptr<Shader> shader, std::int32_t index_count, std::uint32_t pool_selector) {
    std::shared_ptr<IndexBuffer> result;
    auto* const renderer = Renderer::instance();
    std::int32_t option = 0;
    renderer->get_integer(RendererInteger::maximum_primitive_count, &option);
    auto limit = static_cast<std::uint32_t>(option) < POOLED_INDEX_LIMIT_CEILING ? static_cast<std::uint32_t>(option) : POOLED_INDEX_LIMIT_CEILING;
    limit = limit > POOLED_INDEX_LIMIT_FLOOR ? limit : POOLED_INDEX_LIMIT_FLOOR;
    auto& pool = pooled_index_buffers()[pool_selector % POOL_COUNT];
    auto best = index_count;
    for (auto entry = pool.begin(); entry != pool.end(); ++entry) {
        auto const candidate = entry->lock();
        if (!candidate) {
            continue;
        }
        auto const owner = lock_pooled_buffer_owner(*candidate);
        if (shader.get() != owner.get()) {
            continue;
        }
        auto const growth = vertex_range_growth(candidate->free_ranges, index_count, candidate->count);
        if (growth >= 1) {
            auto const total = static_cast<std::uint32_t>(candidate->count) + static_cast<std::uint32_t>(growth);
            if (total <= limit && growth <= best) {
                result = candidate;
                best = growth;
            }
            continue;
        }
        if (growth == 0) {
            result = candidate;
            break;
        }
        if (best > 0 || growth > best) {
            result = candidate;
            best = growth;
        }
    }
    if (result != nullptr) {
        return result;
    }
    result = renderer->create_index_buffer(true);
    result->shader = shader;
    pool.emplace_back(result);
    return result;
}

IndexBuffer::~IndexBuffer() {
    unregister_renderer_object();
    account_uploaded_size(0);
    if (pooled) {
        for (auto& references : pooled_index_buffers()) {
            remove_expired_weak_pointers(references);
        }
    }
}

std::array<std::vector<std::weak_ptr<IndexBuffer>>, 6>& pooled_index_buffers() {
    static std::array<std::vector<std::weak_ptr<IndexBuffer>>, 6> buffers;
    return buffers;
}

}
