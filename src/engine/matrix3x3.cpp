#include "engine/matrix3x3.hpp"

#include <cstddef>
#include <utility>

namespace engine {
template <typename Component>
void Matrix3x3<Component>::set_identity() {
    columns = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
}

template <typename Component>
void Matrix3x3<Component>::transpose() {
    std::swap(columns[0].y, columns[1].x);
    std::swap(columns[0].z, columns[2].x);
    std::swap(columns[1].z, columns[2].y);
}

template <typename Component>
Vector3<Component> Matrix3x3<Component>::operator*(Vector3<Component> const& vector) const {
    return {
        .x = columns[0].x * vector.x + columns[1].x * vector.y + columns[2].x * vector.z,
        .y = columns[0].y * vector.x + columns[1].y * vector.y + columns[2].y * vector.z,
        .z = columns[0].z * vector.x + vector.y * columns[1].z + columns[2].z * vector.z,
    };
}

template struct Matrix3x3<float>;
}
