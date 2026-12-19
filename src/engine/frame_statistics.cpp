#include "engine/frame_statistics.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/engine.hpp"
#include "engine/nlvm/virtual_machine.hpp"
#include "engine/occlusion_culling.hpp"
#include "engine/render_submission.hpp"
#include "engine/render_targets.hpp"
#include "engine/render_view.hpp"
#include "engine/shadow_manager.hpp"
#include "engine/sound_layer.hpp"
#include "engine/sound_layer_impl.hpp"
#include "engine/spin_lock.hpp"
#include "engine/texture.hpp"
#include "engine/transparent_queue.hpp"

#include <atomic>
#include <cstdint>
#include <utility>

namespace engine {
namespace {
std::uint32_t dynamic_buffer_discard_count = 0;
std::uint32_t dynamic_buffer_no_orphan_count = 0;
std::int32_t debug_variable_storage = 0;
}

void collect_frame_statistics(FrameStatistics* statistics) {
    std::int32_t octree_node_count = 0;
    for (auto const* octree : octrees()) {
        octree_node_count += octree->node_count;
    }
    statistics->octree_node_count = octree_node_count;
    statistics->temp_memory = aligned_memory_total();
    statistics->triangle_count = std::exchange(rendered_index_count, {}) / 3;
    auto& lock = occluders_lock();
    lock.lock();
    statistics->occluder_polygon_totals[0] = std::exchange(occluder_polygon_totals[0], {});
    statistics->occluder_polygon_totals[1] = std::exchange(occluder_polygon_totals[1], {});
    lock.unlock();
    statistics->transparent_polygon_count = std::exchange(processed_transparent_item_count, {});
    statistics->draw_call_count = std::exchange(draw_call_count, {});
    statistics->array_buffer_bind_count = std::exchange(array_buffer_bind_count, {});
    statistics->element_buffer_bind_count = std::exchange(element_buffer_bind_count, {});
    statistics->vertex_array_bind_count = std::exchange(vertex_array_bind_count, {});
    statistics->program_switch_count = std::exchange(program_switch_count, {});
    statistics->framebuffer_bind_count = std::exchange(framebuffer_bind_count, {});
    statistics->dynamic_buffer_no_orphan_count = std::exchange(dynamic_buffer_no_orphan_count, {});
    statistics->dynamic_buffer_discard_count = std::exchange(dynamic_buffer_discard_count, {});
    statistics->render_state_reset_count = std::exchange(render_state_reset_count, {});
    statistics->progressive_mesh_level_change_total = std::exchange(progressive_mesh_level_change_total(), {});
    statistics->progressive_mesh_level_selection_count = std::exchange(progressive_mesh_level_selection_count, {});
    statistics->copied_index_count = std::exchange(drawn_index_count, {});
    statistics->global_state_flush_count = std::exchange(flushed_batch_count, {});
    statistics->local_state_flush_count = 0;
    statistics->texture_bind_count = std::exchange(texture_bind_count, {});
    statistics->texture_and_render_buffer_memory = render_buffer_memory + texture_memory;
    statistics->vertex_buffer_memory = vertex_buffer_memory;
    statistics->index_buffer_memory = index_buffer_memory;
    auto* const layer = SoundLayer::instance();
    statistics->sound_layer_value = layer != nullptr ? layer->static_sound_memory() : 0;
    statistics->garbage_collection_milliseconds = static_cast<std::uint32_t>(nlvm::take_garbage_collection_milliseconds());
    statistics->sound_update_microseconds = std::atomic_ref(sound_update_microseconds_total).exchange(0, std::memory_order_acq_rel);
}

std::int32_t debug_variable() {
    auto& lock = debug_variable_lock();
    lock.lock();
    auto const value = debug_variable_storage;
    lock.unlock();
    return value;
}

std::uint32_t& progressive_mesh_level_change_total() {
    static std::uint32_t total = 0;
    return total;
}
}
