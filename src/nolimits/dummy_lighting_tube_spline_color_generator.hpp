#pragma once

#include "engine/matrix.hpp"
#include "nolimits/track_sample_visitors.hpp"
#include "nolimits/tube_spline_color_generator.hpp"

#include <cstdint>

namespace nolimits {
struct DummyLightingTubeSplineColorGenerator : NLCoaster::TubeSplineColorGenerator {
    std::int32_t has_angle_colors() const override;
    std::int32_t color(NLCoaster* coaster, Track* track, engine::Matrix4x3rm<float>* frame, double length, double position, double step,
                       double angle) const override;
};
}
