#pragma once

#include "engine/matrix.hpp"

namespace nolimits {
struct ElementVertex {
    engine::Vector4<double> position;
    bool strict = false;

    engine::Vector3<double> spatial_position() const;
};
}
