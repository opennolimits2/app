#pragma once

#include "engine/matrix4x4.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace engine {

struct PerspectiveShadowMapManager;
struct ShadowMatrices;

struct CubicHull {
    Vector3<double> minimum;
    Vector3<double> maximum;

    Matrix4x4<double> scale_translate_to_fit() const;
};

std::int32_t& cached_shadow_map_resolution();

inline std::array<float, 16> shadow_sample_offsets_constant{};


CubicHull cubic_hull(Vector3<double> const* points, std::int32_t count);

}
