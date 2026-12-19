#pragma once

#include <array>
#include <cstddef>
#include <vector>

namespace engine {

struct LightEntity;
struct ViewState;

enum class LightList : std::size_t {
    all_lights = 0,
    point_inside = 1,
    point_outside = 2,
    spot_inside = 3,
    spot_outside = 4,
};

struct LightRenderLists {
    std::array<std::vector<LightEntity*>, 11> lists{};

    void clear();
    void prepare(ViewState const* view_state);
};

}
