#pragma once

#include "engine/dynamic_bit_set.hpp"
#include "engine/dynamic_draw.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {
struct EntityParameters;
struct IndexedGeometry;
struct RenderStateCacheEntry;
struct RendererContext;
struct TransparentBatch;
struct TransparentEntry;
struct VertexInputLayout;

struct TransparentBatchSource {
    TransparentBatch const* batch;
    DynamicVertexFlag flags;
    std::uint64_t item_index;
};

struct TransparentIndexedSource {
    std::array<std::uint16_t, 6> indices;
    VertexInputLayout const* layout;
};

struct TransparentQueueItem {
    float depth = 0;
    std::int32_t state_index = 0;
    std::uint8_t index_count = 0;
    TransparentBatchSource batch_source;
    TransparentIndexedSource indexed_source;
    EntityParameters* parameters;
    void* render_state;

    bool fill_triangle_item(TransparentEntry const& entry, IndexedGeometry const& geometry, std::uint16_t const* indices);
    VertexInputLayout* item_layout() const;
    EntityParameters* item_parameters() const;
    void* item_render_state() const;
};

struct TransparentQueue {
    std::size_t count = 0;
    std::vector<TransparentQueueItem> items;
    bool sorted = false;

    void sort();
    TransparentQueueItem* extend_queue(std::int32_t item_count);
};

struct TransparentIndexCursor {
    bool second_triangle_pending = false;
    TransparentQueueItem* last_item = nullptr;
    TransparentQueueItem* sentinel = nullptr;
    TransparentQueueItem* current_item = nullptr;
    std::uint64_t consumed_index_count = 0;
};

TransparentIndexCursor& transparent_index_cursor();
inline std::array<std::uint64_t, 2> transparent_index_read_positions{};
inline std::uint64_t processed_transparent_item_count = 0;
void apply_render_state_switches(DynamicBitSet* bit_set);
std::array<DynamicBitSet, 3>& render_state_switch_bit_sets();
std::vector<DynamicBitSet>& registered_render_state_bit_sets();
std::vector<RenderStateCacheEntry>& render_state_cache();
void render_transparent_queue(RendererContext* context, std::uint32_t queue, std::int32_t clear_after, std::uint32_t reserved);
std::array<std::uint64_t, 3>& transparent_queue_item_counts();
inline std::array<std::uint8_t, 3> transparent_queue_has_blended{};
}
