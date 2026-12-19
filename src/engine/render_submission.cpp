#include "engine/render_submission.hpp"

#include "engine/allege.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/entity_parameters.hpp"
#include "engine/game_object.hpp"
#include "engine/index_buffer.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/pending_shaders.hpp"
#include "engine/pool_block_budget.hpp"
#include "engine/program_environment.hpp"
#include "engine/render_queue.hpp"
#include "engine/render_view.hpp"
#include "engine/render_layer_filter.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/scene_matrix_state.hpp"
#include "engine/shader.hpp"
#include "engine/transparent_batch.hpp"
#include "engine/transparent_entry.hpp"
#include "engine/transparent_queue.hpp"
#include "engine/vertex_buffer.hpp"
#include "engine/vertex_input_layout.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
namespace {
std::uint8_t current_object_matrix_prepared = 0;
constexpr std::uint32_t sorted_render_layer = 0x1;
constexpr std::uint64_t QUEUED_ITEM_FLUSH_THRESHOLD = 0x400;

RenderQueue* default_queue(VertexInputLayout* layout, Shader* shader) {
    auto* const queue = &layout->queue;
    if (queue->in_use) {
        return queue;
    }
    if (!layout->queued) {
        layout->queued = true;
        layout->next_with_queues = shader->first_queued_layout;
        shader->first_queued_layout = layout;
    }
    queue->in_use = true;
    shader->append_static_queue(queue);
    return queue;
}

bool sorts_before(Shader const* left, Shader const* right) {
    return left->setup.cutout_count < right->setup.cutout_count;
}

}

namespace {
RenderQueue* matching_static_queue(VertexInputLayout* layout, EntityParameters* parameters) {
    for (auto* queue = layout->first_static_queue; queue != nullptr; queue = queue->next_within_layout) {
        if (queue->entity_parameters.get() == parameters) {
            return queue;
        }
    }
    return nullptr;
}
}

void submit_index_slice(VertexInputLayout* layout, IndexSlice const* slice, EntityParameters* parameters, std::uint32_t type) {
    auto const count = slice->count;
    if (count == 0) {
        return;
    }
    auto* const shader = layout->shader.get();
    auto const flags = shader->setup.flags;
    if (has_flag(flags, ShaderFlag::sorted)) {
        auto const& filter = RenderLayerFilter::instance();
        if ((filter.layer_mask & sorted_render_layer) == 0) {
            return;
        }
        if (filter.submits_immediately) {
            submit_index_indices(shader, layout, parameters, slice->buffer->indices.data() + slice->first, count);
            return;
        }
    }
    auto* const render_state = current_render_objects[0];
    if (parameters == nullptr && render_state != nullptr) {
        layout->queue_index_slice_for_state(render_state, slice, type);
    } else {
        RenderQueue* queue = nullptr;
        if (render_state != nullptr) {
            queue = layout->acquire_render_queue(render_state, parameters, type);
        } else if (parameters == nullptr) {
            queue = default_queue(layout, shader);
        } else {
            if (parameters->queued()) {
                queue = matching_static_queue(layout, parameters);
            }
            if (queue == nullptr) {
                queue = layout->acquire_render_queue(render_state, parameters, type);
            }
        }
        queue->add_index_slice(slice);
    }
    shader->mark_pending_flush();
}

void submit_index_list(VertexInputLayout* layout, IndexList const* list, EntityParameters* parameters, std::uint32_t type) {
    auto const count = list->count;
    if (count == 0) {
        return;
    }
    auto* const shader = layout->shader.get();
    if (has_flag(shader->setup.flags, ShaderFlag::sorted)) {
        auto const& filter = RenderLayerFilter::instance();
        if ((filter.layer_mask & sorted_render_layer) == 0) {
            return;
        }
        if (filter.submits_immediately) {
            submit_index_indices(shader, layout, parameters, list->indices, count);
            return;
        }
    }
    auto* const render_state = current_render_objects[0];
    RenderQueue* queue = nullptr;
    if (render_state != nullptr) {
        queue = layout->acquire_render_queue(render_state, parameters, type);
    } else if (parameters == nullptr) {
        queue = default_queue(layout, shader);
    } else {
        if (parameters->queued()) {
            queue = matching_static_queue(layout, parameters);
        }
        if (queue == nullptr) {
            queue = layout->acquire_render_queue(render_state, parameters, type);
        }
    }
    queue->add_index_list(list);
    shader->mark_pending_flush();
}

void submit_strip_slice(VertexInputLayout* layout, IndexSlice const* slice, EntityParameters* parameters, std::uint32_t type) {
    if (slice->count == 0) {
        return;
    }
    auto* const shader = layout->shader.get();
    if (has_flag(shader->setup.flags, ShaderFlag::sorted)) {
        auto const& filter = RenderLayerFilter::instance();
        if ((filter.layer_mask & sorted_render_layer) == 0) {
            return;
        }
        ASSERT(!filter.submits_immediately);
    }
    auto* const render_state = current_render_objects[0];
    RenderQueue* queue = nullptr;
    if (render_state != nullptr) {
        queue = layout->acquire_render_queue(render_state, parameters, type);
    } else if (parameters == nullptr) {
        queue = default_queue(layout, shader);
    } else {
        if (parameters->queued()) {
            queue = matching_static_queue(layout, parameters);
        }
        if (queue == nullptr) {
            queue = layout->acquire_render_queue(render_state, parameters, type);
        }
    }
    queue->add_strip_range(slice);
    shader->mark_pending_flush();
}

void finish_object_render() {
    auto& states = current_render_objects;
    states[0] = nullptr;
    states[1] = nullptr;
    if (current_object_matrix_prepared != 1) {
        return;
    }
    if (render_queue_queued_count >= QUEUED_ITEM_FLUSH_THRESHOLD) {
        submit_render_queue_if_idle();
    }
    current_object_matrix_prepared = 0;
    MatrixState::current() = &SceneMatrixState::instance().matrices;
}

void flush_pending_shaders(RendererContext* context) {
    auto& pending = PendingShaders::instance().flushed_list();
    if (pending.empty()) {
        return;
    }
    ++flushed_batch_count;
    std::stable_sort(pending.begin(), pending.end(), sorts_before);
    std::uint64_t flushed = 0;
    for (auto* const shader : pending) {
        flushed += shader->flush_render_state(context);
        shader->pending_flush = false;
    }
    rendered_index_count += flushed;
    pending.clear();
}

void set_current_render_object(GameObject* object) {
    current_render_objects[1] = object;
    auto const factor = object->sky_light_factor;
    auto& cached = default_sky_light_factor();
    if (factor == cached) {
        return;
    }
    bool locked = false;
    auto* const context = RendererContext::acquire(Renderer::instance(), &locked);
    try {
        flush_pending_shaders(context);
    } catch (...) {
        context->release(locked);
        throw;
    }
    cached = factor;
    context->release(locked);
}

void submit_index_indices(Shader* shader, VertexInputLayout* layout, EntityParameters* parameters, std::uint16_t const* indices,
                          std::uint32_t count) {
    auto const triangle_count = static_cast<std::int32_t>(count) / 3;
    auto const item_count = has_flag(shader->setup.flags, ShaderFlag::autosprite) ? triangle_count / 2 : triangle_count;
    if (item_count == 0) {
        return;
    }
    auto* const entity = static_cast<GameObject*>(current_render_objects[0]);
    if (entity != nullptr && (current_object_matrix_prepared & 1) == 0) {
        current_object_matrix_prepared = 1;
        auto& state = MatrixState::object();
        MatrixState::current() = &state;
        auto const entity_flags = entity->flags;
        state.valid_bits = {};
        state.camera_relative = has_flag(entity_flags, GameObjectFlag::uniform_scale);
        convert_to_matrix4x4(entity->world, state.model);
    }
    auto const* const buffer = layout->vertex_buffer.get();
    auto const position_array = static_cast<std::int8_t>(buffer->format.position_array);
    if (position_array < 0) {
        return;
    }
    auto const format = buffer->format.array_formats.data()[static_cast<std::uint8_t>(position_array)];
    if (format != VertexArrayFormat::three_floats && format != VertexArrayFormat::four_floats) {
        return;
    }
    if (parameters != nullptr) {
        parameters->add_item_references(item_count);
    }
    auto const sky_light_factor = entity == nullptr ? default_sky_light_factor() : 1.0f;
    auto const queue_mode = shader->setup.sort_order;
    std::uint32_t const queue_index = queue_mode == SortOrder::sort_without_depth_write ? 2u : static_cast<std::uint32_t>(queue_mode != SortOrder::fake_water);
    auto& entry = pending_render_queue_entries().emplace_back();
    auto request = MatrixStateBit::model_view;
    update_matrix_state(request);
    entry.transform = MatrixState::current()->model_view;
    auto const wide_item_count = static_cast<std::int64_t>(item_count);
    transparent_queue_item_counts()[queue_index] += static_cast<std::uint64_t>(wide_item_count);
    if (has_flag(shader->setup.flags, ShaderFlag::blended)) {
        transparent_queue_has_blended[queue_index] = 1;
    }
    entry.type = TransparentEntryType::indexed;
    entry.layout = layout;
    entry.indices = indices;
    entry.parameters = parameters;
    entry.current_render_state = entity;
    entry.object = static_cast<GameObject const*>(current_render_objects[1]);
    entry.object_factor = sky_light_factor;
    entry.queue_index = static_cast<std::uint8_t>(queue_index);
    entry.item_count = item_count;
    entry.flags = shader->setup.flags;
    auto& queued_count = render_queue_queued_count;
    queued_count += static_cast<std::uint64_t>(wide_item_count);
    if (current_object_matrix_prepared == 1) {
        return;
    }
    if (queued_count < QUEUED_ITEM_FLUSH_THRESHOLD) {
        return;
    }
    submit_render_queue_if_idle();
}

void submit_pool_block(TransparentBatch* batch, PoolBlockBudget* budget) {
    auto const item_count = batch->item_count;
    if (item_count == 0) {
        return;
    }
    budget->used_bytes += batch->used_bytes;
    auto const* const shader = batch->shader;
    auto const queue_mode = shader->setup.sort_order;
    std::uint32_t const queue_index = queue_mode == SortOrder::sort_without_depth_write ? 2u : static_cast<std::uint32_t>(queue_mode != SortOrder::fake_water);
    auto& entry = pending_render_queue_entries().emplace_back();
    auto request = MatrixStateBit::model_view;
    update_matrix_state(request);
    entry.transform = MatrixState::current()->model_view;
    transparent_queue_item_counts()[queue_index] += item_count;
    if (has_flag(shader->setup.flags, ShaderFlag::blended)) {
        transparent_queue_has_blended[queue_index] = 1;
    }
    entry.type = TransparentEntryType::batch;
    entry.batch = batch;
    entry.queue_index = static_cast<std::uint8_t>(queue_index);
    entry.item_count = static_cast<std::int32_t>(item_count);
    entry.flags = shader->setup.flags;
    auto& queued_count = render_queue_queued_count;
    queued_count += item_count;
    if (current_object_matrix_prepared == 1) {
        return;
    }
    if (queued_count < QUEUED_ITEM_FLUSH_THRESHOLD) {
        return;
    }
    submit_render_queue_if_idle();
}
}
