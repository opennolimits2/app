#pragma once

#include "engine/display_mode.hpp"
#include "engine/gui/system_cursor.hpp"
#include "engine/renderer.hpp"

#include <array>
#include <memory>
#include <vector>

namespace engine {
struct RendererLight;

struct RendererLightState {
    std::array<std::shared_ptr<Texture const>, GLOBAL_TEXTURE_COUNT> global_textures;
    RendererLight default_light;
    std::vector<RendererLight> point_lights;
    std::vector<RendererLight> spot_shadow_lights;
    std::vector<RendererLight> spot_cookie_lights;
    std::vector<RendererLight> spot_shadow_cookie_lights;

    static RendererLightState& instance();
};
}
