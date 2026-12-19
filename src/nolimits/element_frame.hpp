#pragma once

#include "engine/matrix.hpp"

namespace nolimits {
struct ElementFrame {
    engine::Matrix4x3rm<double> frame;
    double segment_length = 0;
    double roll = 0;

    engine::Vector3<double> position() const;
};
}
