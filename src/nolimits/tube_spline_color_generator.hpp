#pragma once

#include "engine/matrix.hpp"
#include "nolimits/coaster.hpp"

#include <cstdint>

namespace nolimits {

struct NLCoaster::TubeSplineColorGenerator {
    virtual ~TubeSplineColorGenerator() = default;
    virtual std::int32_t has_angle_colors() const = 0;
    virtual std::int32_t color(NLCoaster* coaster, Track* track, engine::Matrix4x3rm<float>* frame, double length, double position, double step,
                               double angle) const = 0;
};

}
