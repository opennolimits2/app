#pragma once

#include "engine/background_job.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/render_targets.hpp"
#include "engine/vector.hpp"

#include <vector>

namespace engine {
struct ShadowMatrices {
    Matrix4x4<double> view;
    Matrix4x4<double> projection;

    void compute_perspective(std::vector<Vector3<double>>& points, Vector3<double> const& eye, Vector3<double> const& light,
                             Vector3<double> const& view_direction, bool body_direction, double near);
};
}
