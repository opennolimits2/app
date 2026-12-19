#include "engine/engine_initialization.hpp"
#include "nolimits/compute_detail_levels_task.hpp"
#include "nolimits/terrain_view_job.hpp"

#include <cstdint>

namespace nolimits {
std::int32_t& terrain_triangle_cache_size() {
    return engine::EngineInitParameters::instance().vertex_cache_size;
}

}
