#include "nolimits/editor_tool_input.hpp"

#include "nolimits/editor_snap.hpp"
#include "nolimits/main_application.hpp"

#include <cmath>
#include <cstdint>

namespace nolimits {

double rotation_angle_from_pixels(std::int32_t pixels, bool snapping) {
    if (pixels == 0) {
        return 0.0;
    }
    auto const scaled = static_cast<double>(pixels) * 0.05;
    auto const magnitude = std::pow(std::fabs(scaled), 1.8);
    auto angle = scaled < 0.0 ? -magnitude : magnitude;
    if (snapping) {
        EditorSnap snap;
        snap.initialize(true);
        snap.snap_angle(&angle);
    }
    return angle;
}

}
