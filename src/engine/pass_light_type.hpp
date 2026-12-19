#pragma once

#include <cstdint>

namespace engine {

enum class PassLightType : std::uint8_t {
    none = 0,
    light = 1,
    three_lights = 2,
    spot_shadow_light = 3,
    spot_cookie_light = 4,
    spot_shadow_cookie_light = 5,
};

}
