#include "engine/renderer_light_state.hpp"

namespace engine {
RendererLightState& RendererLightState::instance() {
    static RendererLightState state;
    return state;
}
}
