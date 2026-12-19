#pragma once

#include "nolimits/bolt_flange_parameters.hpp"
#include "engine/scalar_math.hpp"

namespace nolimits {

inline BoltFlangeParameters arrow_flange_parameters() {
    return {.start_angle = engine::radians(90.0f),
            .bolt_size = 0.0f,
            .diameter_override = 0.1f,
            .reversed = false,
            .adds_wedge_heads = false,
            .places_bolts = true,
            .skips_plate = false,
            .sinks_into_tube = false,
            .low_render_layer = false,
            .overrides_diameter = false};
}

}
