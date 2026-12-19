#include "engine/occlusion_culling.hpp"

#include "engine/game_object.hpp"
#include "engine/video_stream.hpp"

#include <algorithm>
#include <cstdint>

namespace engine {
void SoftwareOcclusionState::add_object_to_render(GameObject const* object, std::int32_t level_of_detail) {
    object_lists[3].push_back({.object = object, .level_of_detail = level_of_detail});
}
}
