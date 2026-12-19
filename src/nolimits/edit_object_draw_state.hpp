#pragma once

#include "engine/frustum.hpp"
#include "engine/game_object.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/edit_object_draw_view.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
struct EditObjectDrawState {
    std::uint32_t color = 0;
    std::array<float, 3> scale_origin = {};
    std::uint32_t pixel_size = 0;
    bool view_mode = false;
    std::array<float, 3> light_direction = {};
    std::array<std::uint32_t, 3> light_colors = {};

    bool matches(EditObjectDrawState const& other) const;
    float scale_for(EditObjectDrawView* view) const;
};
}
