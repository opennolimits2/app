#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/matrix.hpp"
#include "engine/mesh_conversion.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/vector.hpp"
#include "engine/vertex.hpp"

#include <cstdint>
#include <map>

namespace nolimits {
struct CreationVertex {
    engine::Vertex vertex;
    engine::Vector3<float> tangent;
    engine::Vector3<float> binormal;
    bool has_tangent_space = false;

    void copy_tangent_space(CreationVertex const& source);
};
}
