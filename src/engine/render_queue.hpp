#pragma once

#include "engine/entity_parameters.hpp"
#include "engine/index_list.hpp"
#include "engine/index_range.hpp"
#include "engine/index_slice.hpp"
#include "engine/intrusive_pointer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {

struct GameObject;
struct IndexListCursor;
struct VertexInputLayout;

struct RenderQueueEntityBlock {
    static constexpr std::uint64_t entity_capacity = 0x20;

    std::uint64_t count = 0;
    std::array<GameObject const*, entity_capacity> entities;
};

struct RenderQueue {
    RenderQueue* next_within_state = nullptr;
    RenderQueue* next_within_layout = nullptr;
    IntrusivePointer<EntityParameters> entity_parameters;
    VertexInputLayout* layout = nullptr;
    std::uint16_t packed_fade = 0;
    bool in_use = false;
    std::vector<IndexList> index_lists;
    IndexList* index_lists_end = nullptr;
    std::vector<IndexRange> index_ranges;
    IndexRange* index_ranges_end = nullptr;
    std::vector<IndexRange> strips;
    std::uint64_t strip_count = 0;
    IndexRange pending_range;
    std::uint64_t generated_first = 0;
    std::uint64_t generated_end = 0;
    IndexSlice const* source_slice = nullptr;
    std::vector<std::unique_ptr<RenderQueueEntityBlock>> entity_blocks;
    std::uint64_t entity_count = 0;

    RenderQueue() = default;
    ~RenderQueue();
    RenderQueue(RenderQueue const&) = delete;
    RenderQueue& operator=(RenderQueue const&) = delete;
    void initialize(VertexInputLayout* owner_layout, EntityParameters* parameters, std::uint16_t fade);
    void release_entity_blocks();
    void reset();
    void add_entity(GameObject const* entity);
    void finalize_index_ranges();
    void add_index_slice(IndexSlice const* slice);
    void add_index_list(IndexList const* list);
    void add_strip_range(IndexSlice const* slice);
    void append_index_range(IndexRange const& range);
    void append_index_list(IndexRange const& range);
    void clear_queue_ranges();
    void recycle_queue(std::vector<RenderQueue*>& free_queues);
    void copy_index_lists(IndexListCursor* cursor, std::uint64_t count, void* destination) const;
};

inline std::vector<std::unique_ptr<RenderQueueEntityBlock>> render_queue_free_entity_blocks;

}
