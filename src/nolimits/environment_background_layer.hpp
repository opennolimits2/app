#pragma once

#include "engine/file_path.hpp"
#include "nolimits/trapezoid_range.hpp"

namespace nolimits {
struct EnvironmentBackgroundLayer {
    engine::FilePath texture;
    engine::FilePath plant_mask;
    TrapezoidRange height_trapezoid;
    TrapezoidRange slope_trapezoid{.points = {0.0f, 0.0f, 90.0f, 90.0f}};
    float coverage = 1;
    float noise = 0.1f;
    float noise_detail = 1;
    float repeats = 1;

    void copy_values(EnvironmentBackgroundLayer const& source);
};
}
