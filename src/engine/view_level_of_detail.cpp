#include "engine/view_level_of_detail.hpp"

#include "engine/renderer.hpp"

namespace engine {
ViewLevelOfDetail& ViewLevelOfDetail::current() {
    static ViewLevelOfDetail level_of_detail = {
        .distance_bias = 0,
        .distance_scale = 1,
        .position = {},
        .view_direction = {.x = 0, .y = 0, .z = -1},
    };
    return level_of_detail;
}
}
