#pragma once

#include "engine/gui/gui_window.hpp"
#include "engine/vector.hpp"
#include "nolimits/editor.hpp"

#include <cstdint>

namespace nolimits {
struct EditorSnap {
    double distance;
    double angle;
    bool enabled;
    void apply(engine::Vector3<float>* position) const;
    void snap_angle_single(float* angle) const;
    void snap_distance(double* distance) const;
    void snap_position(engine::Vector3<double>* position) const;
    void initialize(bool is_enabled, double multiplier = 1.0, double divisor = 1.0);
    void snap_angle(double* value) const;
};
}
