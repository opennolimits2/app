#include "engine/engine_option.hpp"

#include "engine/renderer.hpp"

#include <cstdint>

namespace engine {
GroundFogEntity::GroundFogEntity() : EntityWithStateBit(RenderStateSwitchFlag::water_cutout) {
    index = static_cast<std::uint32_t>(register_render_state_switch());
}
}
