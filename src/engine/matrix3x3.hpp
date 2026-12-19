#pragma once

#include "engine/vector.hpp"

#include <array>

namespace engine {

template <typename Component>
struct Matrix3x3 {
    std::array<Vector3<Component>, 3> columns;

    void set_identity();
    void transpose();
    Vector3<Component> operator*(Vector3<Component> const& vector) const;
};

}
