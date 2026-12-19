#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {
enum class LightGroup : std::size_t {
    directional = 0,
    point = 1,
    spot_shadow = 2,
    spot_cookie = 3,
    spot_shadow_cookie = 4,
};

inline std::array<std::int32_t, 5> active_light_counts{};
}
