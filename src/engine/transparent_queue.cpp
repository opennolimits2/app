#include "engine/transparent_queue.hpp"

#include "engine/allege.hpp"
#include "engine/bounding_volume.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/entity_parameters.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/program_environment.hpp"
#include "engine/render_queue.hpp"
#include "engine/render_state_cache_entry.hpp"
#include "engine/render_view.hpp"
#include "engine/shader.hpp"
#include "engine/transparent_batch.hpp"
#include "engine/transparent_depth_less.hpp"
#include "engine/transparent_state_depth_less.hpp"
#include "engine/vector.hpp"
#include "engine/vertex_input_layout.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace engine {
namespace {
constexpr std::uint64_t QUAD_INDEX_COUNT = 6;
constexpr std::uint32_t QUAD_VERTEX_COUNT = 4;
constexpr std::uint32_t unfaded_packed_fade = 0;
constexpr std::size_t unchanged_bit_set = 0;
constexpr std::size_t applied_bit_set = 1;

constexpr std::size_t NO_RUN = ~std::size_t{0};

void sort_run_by_state(TransparentQueueItem* items, std::size_t run_start, std::size_t run_end) {
    std::sort(items + run_start, items + run_end, TransparentStateDepthLess{});
}
}

void TransparentQueue::sort() {
    if (count < 2) {
        return;
    }
    std::sort(items.begin(), items.begin() + static_cast<std::ptrdiff_t>(count), TransparentDepthLess{});
    auto const sorted_count = count;
    auto run_start = NO_RUN;
    auto run_state = std::int32_t{-1};
    auto states_differ = false;
    for (std::size_t index = 0; index != sorted_count; ++index) {
        auto const& item = items[index];
        if (item.index_count == 0 && has_flag(item.batch_source.flags, DynamicVertexFlag::sorted_by_state)) {
            if (run_start == NO_RUN) {
                run_state = item.state_index;
                run_start = index;
            } else {
                states_differ = states_differ || item.state_index != run_state;
            }
            continue;
        }
        if (run_start == NO_RUN) {
            continue;
        }
        if (states_differ) {
            sort_run_by_state(items.data(), run_start, index);
            states_differ = false;
        }
        run_start = NO_RUN;
    }
    if (run_start != NO_RUN && states_differ) {
        sort_run_by_state(items.data(), run_start, sorted_count);
    }
}

namespace {
struct TransparentRenderState {
    RendererContext* context;
    Shader* shader = nullptr;
    std::int64_t state_index = 0;
    std::int64_t bit_set_index = 0;

    void select(std::int32_t index, bool always_apply) {
        state_index = index;
        auto const& entry = render_state_cache()[state_index];
        shader = const_cast<Shader*>(entry.shader);
        default_sky_light_factor() = entry.factor;
        auto const new_bit_set_index = static_cast<std::int64_t>(entry.bit_set_index);
        if (!always_apply && static_cast<std::int32_t>(new_bit_set_index) == static_cast<std::int32_t>(bit_set_index)) {
            return;
        }
        auto& bit_sets = render_state_switch_bit_sets();
        if (bit_sets[applied_bit_set].assign_exclusive_or(bit_sets[unchanged_bit_set], registered_render_state_bit_sets()[static_cast<std::size_t>(new_bit_set_index)])) {
            apply_render_state_switches(&bit_sets[applied_bit_set]);
        }
        bit_set_index = new_bit_set_index;
    }

    std::uint64_t flush() const {
        return shader->flush_render_state(context);
    }

    DynamicDraw* begin_draw(TransparentQueueItem const& item) const {
        auto const flags = item.batch_source.flags;
        auto* const draw = begin_dynamic_draw(context, shader, &flags);
        draw->begin_primitives(DynamicPrimitiveType::quads);
        return draw;
    }
};

void end_transparent_draw(DynamicDraw* draw) {
    draw->end_primitives();
    end_dynamic_draw(draw);
}

}

std::array<std::uint64_t, 3>& transparent_queue_item_counts() {
    static std::array<std::uint64_t, 3> counts = {};
    return counts;
}

void render_transparent_queue(RendererContext* context, std::uint32_t queue_index, std::int32_t clear_after, std::uint32_t) {
    submit_render_queue();
    wait_render_queue();
    auto const slot = static_cast<std::int64_t>(static_cast<std::int32_t>(queue_index));
    auto& queue = transparent_queues().data()[slot];
    if (queue.count == 0) {
        return;
    }
    if (!std::atomic_ref{queue.sorted}.exchange(true, std::memory_order_acq_rel)) {
        queue.sort();
    }
    auto* const first = queue.items.data();
    auto const count = queue.count;
    transparent_index_read_positions = {0, 0};
    auto& cursor = transparent_index_cursor();
    cursor.last_item = first + count - 1;
    cursor.sentinel = first - 1;
    cursor.current_item = first + count - 1;
    cursor.consumed_index_count = 0;
    cursor.second_triangle_pending = false;
    auto* item = first + count - 1;
    TransparentRenderState state = {.context = context};
    state.select(item->state_index, true);
    DynamicDraw* draw = nullptr;
    RenderQueue* render_queue = nullptr;
    VertexInputLayout* layout = nullptr;
    void* render_state = nullptr;
    EntityParameters* previous_parameters = nullptr;
    EntityParameters* parameters = nullptr;
    std::uint64_t index_cursor = 0;
    std::uint64_t drawn_count = 0;
    if (item->index_count != 0) {
        layout = item->item_layout();
        previous_parameters = item->item_parameters();
        render_state = item->item_render_state();
        render_queue = layout->acquire_render_queue(render_state, previous_parameters, unfaded_packed_fade);
    } else {
        draw = state.begin_draw(*item);
    }
    for (;; --item) {
        if (item->index_count != 0) {
            if (draw != nullptr) {
                end_transparent_draw(draw);
                draw = nullptr;
                state.select(item->state_index, false);
                parameters = item->item_parameters();
                render_state = item->item_render_state();
                layout = item->item_layout();
                render_queue = layout->acquire_render_queue(render_state, parameters, unfaded_packed_fade);
            } else if (item->state_index != static_cast<std::int32_t>(state.state_index)) {
                drawn_count += state.flush();
                state.select(item->state_index, false);
                parameters = item->item_parameters();
                render_state = item->item_render_state();
                layout = item->item_layout();
                render_queue = layout->acquire_render_queue(render_state, parameters, unfaded_packed_fade);
            } else if (item->item_layout() == layout) {
                parameters = item->item_parameters();
                auto* const new_render_state = item->item_render_state();
                if (new_render_state == render_state) {
                    if (parameters != previous_parameters) {
                        render_queue = layout->acquire_render_queue(render_state, parameters, unfaded_packed_fade);
                    }
                } else {
                    render_queue = layout->acquire_render_queue(new_render_state, parameters, unfaded_packed_fade);
                    render_state = new_render_state;
                }
            } else {
                auto* const new_layout = item->item_layout();
                if (new_layout->first_static_queue != nullptr || new_layout->first_moveable_queue != nullptr) {
                    drawn_count += state.flush();
                }
                parameters = item->item_parameters();
                render_state = item->item_render_state();
                render_queue = new_layout->acquire_render_queue(render_state, parameters, unfaded_packed_fade);
                layout = new_layout;
            }
            ASSERT(render_queue->generated_end == 0 || render_queue->generated_end == index_cursor);
            if (render_queue->generated_end == 0) {
                render_queue->generated_first = index_cursor;
            }
            index_cursor += item->index_count;
            render_queue->generated_end = index_cursor;
            if (parameters != nullptr && clear_after != 0 && parameters->release_reference()) {
                parameters = nullptr;
            }
        } else {
            if (draw == nullptr) {
                auto const flushed = state.flush();
                state.select(item->state_index, false);
                drawn_count += flushed;
                draw = state.begin_draw(*item);
                render_queue = nullptr;
                layout = nullptr;
                render_state = nullptr;
                previous_parameters = nullptr;
            } else if (item->state_index != static_cast<std::int32_t>(state.state_index)) {
                end_transparent_draw(draw);
                state.select(item->state_index, false);
                draw = state.begin_draw(*item);
            }
            drawn_count += QUAD_INDEX_COUNT;
            auto const* const batch = item->batch_source.batch;
            auto const bytes = batch->vertex_stride * QUAD_VERTEX_COUNT;
            std::memcpy(draw->advance_primitive(), batch->vertex_data.data() + item->batch_source.item_index * bytes, bytes);
            parameters = previous_parameters;
        }
        previous_parameters = parameters;
        if (item == first) {
            break;
        }
    }
    if (draw != nullptr) {
        end_transparent_draw(draw);
    } else {
        drawn_count += state.flush();
    }
    transparent_index_read_positions = {0, 0};
    cursor.last_item = nullptr;
    cursor.sentinel = nullptr;
    cursor.current_item = nullptr;
    cursor.consumed_index_count = 0;
    cursor.second_triangle_pending = false;
    auto const& unchanged = render_state_switch_bit_sets()[unchanged_bit_set];
    auto const word_count = (unchanged.bit_count + 63) >> 6;
    for (std::uint32_t word = 0; word != word_count; ++word) {
        if (unchanged.words[word] == 0) {
            continue;
        }
        auto& applied = render_state_switch_bit_sets()[applied_bit_set];
        applied.assign(unchanged);
        apply_render_state_switches(&applied);
        break;
    }
    if (clear_after != 0) {
        queue.count = 0;
        auto& counts = transparent_queue_item_counts();
        processed_transparent_item_count += counts.data()[slot];
        counts.data()[slot] = 0;
        transparent_queue_has_blended.data()[slot] = 0;
    }
    rendered_index_count += drawn_count;
}

std::array<DynamicBitSet, 3>& render_state_switch_bit_sets() {
    static std::array<DynamicBitSet, 3> bit_sets = {DynamicBitSet(0u), DynamicBitSet(0u), DynamicBitSet(0u)};
    return bit_sets;
}

std::vector<DynamicBitSet>& registered_render_state_bit_sets() {
    static std::vector<DynamicBitSet> list;
    return list;
}

std::vector<RenderStateCacheEntry>& render_state_cache() {
    static std::vector<RenderStateCacheEntry> cache;
    return cache;
}

TransparentQueueItem* TransparentQueue::extend_queue(std::int32_t item_count) {
    auto const first_new = count;
    count = first_new + static_cast<std::size_t>(static_cast<std::int64_t>(item_count));
    if (items.size() < count) {
        items.resize(count);
    }
    std::atomic_ref{sorted}.store(false, std::memory_order_release);
    return items.data() + first_new;
}
}
