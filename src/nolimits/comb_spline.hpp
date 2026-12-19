#pragma once

#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/track_sample_consumer.hpp"
#include "nolimits/track_sample_visitors.hpp"
#include "nolimits/tube_spline_color_generator.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
struct NLCoaster;
struct EditObject;
struct Track;

struct CombSplineValue {
    double first;
    double second;
    std::array<std::uint32_t, 2> colors;
};

}
