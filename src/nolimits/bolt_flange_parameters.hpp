#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
struct BoltFlangeParameters {
    float start_angle;
    float bolt_size;
    float diameter_override;
    bool reversed;
    bool adds_wedge_heads;
    bool places_bolts;
    bool skips_plate;
    bool sinks_into_tube;
    bool low_render_layer;
    bool overrides_diameter;
};
}
