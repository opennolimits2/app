#include "engine/engine_cache.hpp"

#include "engine/dynamic_draw.hpp"
#include "engine/engine.hpp"
#include "engine/engine_shutdown.hpp"
#include "engine/index_buffer.hpp"
#include "engine/light.hpp"
#include "engine/pending_shaders.hpp"
#include "engine/render_state_cache_entry.hpp"
#include "engine/transparent_queue.hpp"
#include "engine/vertex_buffer.hpp"
#include "engine/vertex_buffer_bind_setup.hpp"

#include <cstddef>
#include <new>

namespace engine {
void release_cached_resources() {
    for (auto& list : light_entity_lists()) {
        list.shrink_to_fit();
    }
    pooled_vertex_buffers().shrink_to_fit();
    for (auto& list : pooled_index_buffers()) {
        list.shrink_to_fit();
    }
    vertex_buffer_bind_setups().shrink_to_fit();
    octrees().shrink_to_fit();
    registered_render_state_bit_sets().shrink_to_fit();
    render_state_cache().shrink_to_fit();
    PendingShaders::instance().shrink_to_fit();
}
}
