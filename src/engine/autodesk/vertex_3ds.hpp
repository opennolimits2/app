#pragma once

#include "engine/matrix4x4.hpp"
#include "engine/vector.hpp"

namespace engine::autodesk {
struct Vertex_3DS {
    Vector3<float> position;
    Vector2<float> texture_coordinate;

    Vertex_3DS sample_corner(Matrix4x4<float> const& inverse) const;
};
}
