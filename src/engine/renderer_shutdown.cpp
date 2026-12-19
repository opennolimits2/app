#include "engine/aligned_memory.hpp"
#include "engine/allege.hpp"
#include "engine/engine_initialization.hpp"
#include "engine/engine_shutdown.hpp"
#include "engine/light_group.hpp"
#include "engine/log_function.hpp"
#include "engine/render_queue.hpp"
#include "engine/render_queue_slot.hpp"
#include "engine/render_target_attachment_bit.hpp"
#include "engine/render_view.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_light_state.hpp"
#include "engine/shadow_manager.hpp"
#include "engine/thread.hpp"
#include "engine/transparent_entry.hpp"
#include "engine/video_stream.hpp"

#include <atomic>
#include <cstddef>
#include <memory>

namespace engine {

namespace {

constexpr std::size_t GLOBAL_TEXTURE_REFERENCE_COUNT = 0x3f;

}

void free_render_queue_entity_blocks() {
    auto& pool = render_queue_free_entity_blocks;
    auto const freed = pool.size();
    pool.clear();
    log_verbose("Total entity blocks freed: %zu\n", freed);
}

void stop_transparent_processing() {
    auto* const processing = parallel_transparent_processing.get();
    if (processing == nullptr || processing->thread == nullptr) {
        return;
    }
    submit_render_queue();
    wait_render_queue();
    for (auto& slot : render_queue_slots()) {
        ASSERT(slot.entries.empty());
        ASSERT(!std::atomic_ref{slot.in_flight}.load(std::memory_order_acquire));
    }
    ASSERT(pending_render_queue_entries().empty());
    push_render_queue_command({});
    processing->thread->join();
    processing->thread.reset();
}

void release_renderer_light_state() {
    auto& references = RendererLightState::instance().global_textures;
    for (std::size_t index = 0; index != GLOBAL_TEXTURE_REFERENCE_COUNT; ++index) {
        references[index].reset();
    }
    RendererLightState::instance().spot_cookie_lights.clear();
    RendererLightState::instance().spot_shadow_lights.clear();
    RendererLightState::instance().point_lights.clear();
    RendererLightState::instance().spot_shadow_cookie_lights.clear();
    auto& light_counts = active_light_counts;
    light_counts[1] = 0;
    light_counts[3] = 0;
    light_counts[2] = 0;
    light_counts[4] = 0;
    render_target_attachment_bits &= ~light_attachment_bits;
}

}
