#include "engine/sdl/sdl_renderer_shutdown.hpp"

#include "engine/allege.hpp"
#include "engine/background_job.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/engine.hpp"
#include "engine/engine_initialization.hpp"
#include "engine/engine_option.hpp"
#include "engine/engine_shutdown.hpp"
#include "engine/fatal_error.hpp"
#include "engine/index_buffer.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/light.hpp"
#include "engine/log_function.hpp"
#include "engine/memory_pool.hpp"
#include "engine/octree.hpp"
#include "engine/opengl/gl_frame_buffer.hpp"
#include "engine/opengl/opengl_renderer.hpp"
#include "engine/pending_shaders.hpp"
#include "engine/render_options.hpp"
#include "engine/water_render_helper.hpp"
#include "engine/render_view.hpp"
#include "engine/renderer_light_state.hpp"
#include "engine/renderer.hpp"
#include "engine/perspective_shadow_map_manager.hpp"
#include "engine/shadow_manager.hpp"
#include "engine/shader.hpp"
#include "engine/shadow_reset.hpp"
#include "engine/shared_resource_key.hpp"
#include "engine/shared_resource_key_less.hpp"
#include "engine/shared_resource.hpp"
#include "engine/transparent_queue.hpp"
#include "engine/vertex_buffer.hpp"
#include "engine/video_stream.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <string>
#include <typeinfo>
#include <utility>
#include <vector>

namespace engine::sdl {

namespace {

constexpr std::uint32_t GLOBAL_TEXTURE_REFERENCE_COUNT = 0x3f;

void release_engine_octree(std::unique_ptr<Octree>& slot) {
    if (slot != nullptr) {
        slot->unregister_from_engine();
        ASSERT(!slot->has_objects());
    }
    slot.reset();
}

template <typename Reference>
void report_live_references(std::vector<std::weak_ptr<Reference>> const& references, char const* format) {
    std::size_t live = 0;
    for (auto const& reference : references) {
        if (reference.lock() != nullptr) {
            ++live;
        }
    }
    if (live != 0) {
        log_warning(format, live);
    }
}

void report_shared_resource_leftovers(SharedResourceRegistry const& registry) {
    auto first = true;
    for (auto const& [key, entry] : registry) {
        auto const owner = entry.lock();
        if (owner != nullptr) {
            if (first) {
                log_leveled(LogLevel::warning, "%s\n", "Warning: shared resource ex map contains elements!");
            }
            auto const& resource = *owner;
            std::string const name = typeid(resource).name();
            log_detail("Class: %s\n", name.c_str());
            first = false;
        }
    }
}

}

void deinitialize_renderer() {
    log_leveled(LogLevel::detail, "%s", "deinitRenderer...\n");
    {
        JobState job;
        finish_background_jobs(job, true);
        prune_expired_weak_references(true);
    }
    wait_for_background_jobs(10000);
    weak_reference_registry().clear();
    stop_transparent_processing();
    release_memory_pools();
    water_render_helper().reset();
    PerspectiveShadowMapManager::destroy_instance();
    release_engine_octree(scene_octree());
    release_engine_octree(secondary_octree());
    light_octree_storage().reset();
    ASSERT(octrees().empty());
    octrees().clear();
    water_cutout_switch.reset();
    for (auto* const list : {&light_entity_lists()[1], &light_entity_lists()[0], &light_entity_lists()[2]}) {
        for (auto& light : *list) {
            light.reset();
        }
        list->clear();
    }
    video_stream_registry().clear();
    blank_color_video_texture_cache().reset();
    blank_luma_video_texture_cache().reset();
    blank_chroma_video_texture_cache().reset();
    dynamic_draw_helper_owner().reset();
    current_dynamic_draw_helper = nullptr;
    if (Renderer::instance() != nullptr) {
        release_renderer_light_state();
    }
    report_live_references(shader_cache(), "Warning: shared RenderState vector contains %zu elements!\n");
    report_live_references(pooled_vertex_buffers(), "Warning: shared VertexBuffer vector contains %zu elements!\n");
    pooled_vertex_buffers().clear();
    for (auto& references : pooled_index_buffers()) {
        report_live_references(references, "Warning: shared IndexBuffer vector contains %zu elements!\n");
        references.clear();
    }
    shader_cache().clear();
    auto& registry = shared_resource_registry();
    if (!fatal_error_reported && !registry.empty()) {
        report_shared_resource_leftovers(registry);
    }
    registry.clear();
    for (auto& queue : transparent_queues()) {
        queue.count = 0;
        queue.items.clear();
    }
    if (Renderer::instance() != nullptr) {
        for (std::uint32_t index = 0; index != GLOBAL_TEXTURE_REFERENCE_COUNT; ++index) {
            if (RendererLightState::instance().global_textures[index] != nullptr) {
                log_warning("Warning: global texture array contains elements (at index %d)!\n", static_cast<std::int32_t>(index));
                break;
            }
        }
    }
    PendingShaders::instance().clear();
    opengl::mirror_texture.reset();
    free_render_queue_entity_blocks();
    log_leveled(LogLevel::detail, "%s", "...deinitRenderer\n");
}

}
