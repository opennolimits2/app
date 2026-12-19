#include "engine/render_queue.hpp"

#include "engine/allege.hpp"
#include "engine/index_buffer.hpp"
#include "engine/index_list_cursor.hpp"
#include "engine/material_shader.hpp"
#include "engine/renderer.hpp"
#include "engine/shader_execution.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <memory>
#include <new>
#include <utility>
#include <vector>

namespace engine {
namespace {
constexpr std::uint32_t SMALL_SLICE_LIMIT = 0x60;

std::unique_ptr<RenderQueueEntityBlock> take_entity_block() {
    auto& pool = render_queue_free_entity_blocks;
    if (pool.empty()) {
        return std::make_unique<RenderQueueEntityBlock>();
    }
    auto block = std::move(pool.back());
    pool.pop_back();
    block->count = 0;
    return block;
}

bool precedes(IndexRange const& left, IndexRange const& right) {
    return left.buffer < right.buffer || (left.buffer == right.buffer && left.first < right.first);
}

void merge_adjacent_index_ranges(IndexRange* first, IndexRange* end) {
    for (auto* current = end - 1; current != first; --current) {
        auto* const previous = current - 1;
        if (previous->buffer == current->buffer && current->first == previous->count + previous->first) {
            previous->count = current->count + previous->count;
            current->count = 0;
        }
    }
}
}

void RenderQueue::append_index_range(IndexRange const& range) {
    auto* const end = index_ranges_end;
    if (end != index_ranges.data() + index_ranges.size()) {
        index_ranges_end = end + 1;
        *end = range;
        return;
    }
    index_ranges.push_back(range);
    index_ranges_end = index_ranges.data() + index_ranges.size();
}

void RenderQueue::append_index_list(IndexRange const& range) {
    auto const* const indices = range.buffer->indices.data() + range.first;
    auto* slot = index_lists_end;
    if (slot == index_lists.data() + index_lists.size()) {
        slot = &index_lists.emplace_back();
    }
    index_lists_end = slot + 1;
    slot->indices = indices;
    slot->count = range.count;
}

void RenderQueue::release_entity_blocks() {
    if (entity_blocks.empty()) {
        return;
    }
    auto& pool = render_queue_free_entity_blocks;
    std::move(entity_blocks.rbegin(), entity_blocks.rend(), std::back_inserter(pool));
    entity_blocks.clear();
    entity_count = 0;
}

RenderQueue::~RenderQueue() {
    ASSERT(entity_parameters == nullptr);
    release_entity_blocks();
}

void RenderQueue::initialize(VertexInputLayout* owner_layout, EntityParameters* parameters, std::uint16_t fade) {
    entity_parameters = IntrusivePointer<EntityParameters>::retained(parameters);
    layout = owner_layout;
    packed_fade = fade;
    ASSERT(entity_blocks.empty());
}

void RenderQueue::reset() {
    source_slice = nullptr;
    entity_parameters.reset();
    layout = nullptr;
    release_entity_blocks();
}

void RenderQueue::add_entity(GameObject const* entity) {
    if (entity_blocks.empty()) {
        auto& block = entity_blocks.emplace_back(take_entity_block());
        block->entities[0] = entity;
        block->count = 1;
        entity_count = 1;
        return;
    }
    auto& last = *entity_blocks.back();
    auto const count = last.count;
    if (count < RenderQueueEntityBlock::entity_capacity) {
        last.count = count + 1;
        last.entities[count] = entity;
        ++entity_count;
        return;
    }
    auto& block = entity_blocks.emplace_back(take_entity_block());
    block->entities[0] = entity;
    block->count = 1;
    ++entity_count;
}

void RenderQueue::add_index_slice(IndexSlice const* slice) {
    IndexRange const range = {.buffer = slice->buffer, .first = slice->first, .count = slice->count};
    if (range.count > SMALL_SLICE_LIMIT) {
        append_index_range(range);
        return;
    }
    if (index_lists_end != index_lists.data()) {
        append_index_list(range);
        return;
    }
    if (pending_range.count == 0) {
        pending_range = range;
        return;
    }
    append_index_list(pending_range);
    pending_range.count = 0;
    append_index_list(range);
}

void RenderQueue::add_index_list(IndexList const* list) {
    auto* const slot = index_lists_end;
    if (slot != index_lists.data() + index_lists.size()) {
        slot->indices = list->indices;
        slot->count = list->count;
        index_lists_end = slot + 1;
        return;
    }
    index_lists.push_back(*list);
    index_lists_end = index_lists.data() + index_lists.size();
}

void RenderQueue::add_strip_range(IndexSlice const* slice) {
    IndexRange const range = {.buffer = slice->buffer, .first = slice->first, .count = slice->count};
    if (strip_count != strips.size()) {
        strips[strip_count] = range;
    } else {
        strips.push_back(range);
    }
    ++strip_count;
}

void RenderQueue::finalize_index_ranges() {
    auto const count = pending_range.count;
    if (count != 0) {
        if (index_lists_end == index_lists.data()) {
            append_index_range(pending_range);
        } else {
            append_index_list(pending_range);
        }
        pending_range.count = 0;
    }
    auto* const first = index_ranges.data();
    auto* const end = index_ranges_end;
    if (end - first < 2) {
        return;
    }
    std::sort(first, end, precedes);
    merge_adjacent_index_ranges(index_ranges.data(), index_ranges_end);
}

void RenderQueue::clear_queue_ranges() {
    index_lists_end = index_lists.data();
    index_ranges_end = index_ranges.data();
    strip_count = 0;
    pending_range.count = 0;
    generated_first = 0;
    generated_end = 0;
    release_entity_blocks();
    in_use = 0;
}

void RenderQueue::recycle_queue(std::vector<RenderQueue*>& free_queues) {
    reset();
    ASSERT(next_within_state == nullptr);
    free_queues.push_back(this);
}

void RenderQueue::copy_index_lists(IndexListCursor* cursor, std::uint64_t count, void* destination) const {
    auto const consumed = cursor->consumed;
    cursor->consumed = consumed + count;
    auto const* list = index_lists.data();
    auto const* const lists_end = index_lists_end;
    auto const list_count = static_cast<std::uint64_t>(lists_end - list);
    auto index = cursor->list_index;
    if (index >= list_count) {
        return;
    }
    auto start = cursor->list_start;
    while (consumed >= start + list[index].count) {
        start = start + list[index].count;
        ++index;
        cursor->list_start = start;
        cursor->list_index = index;
        if (index == list_count) {
            return;
        }
    }
    auto const offset = consumed - start;
    list += index;
    auto* output = static_cast<std::uint16_t*>(destination);
    auto available = std::uint64_t{list->count} - offset;
    auto copied = available < count ? available : count;
    std::memcpy(output, list->indices + offset, copied * sizeof(std::uint16_t));
    if (available >= count) {
        return;
    }
    while (true) {
        cursor->list_start += list->count;
        cursor->list_index += 1;
        ++list;
        if (list == lists_end) {
            return;
        }
        output += copied;
        count -= copied;
        available = list->count;
        copied = available < count ? available : count;
        std::memcpy(output, list->indices, copied * sizeof(std::uint16_t));
        if (count <= available) {
            return;
        }
    }
}
}
