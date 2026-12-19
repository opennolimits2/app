#pragma once

#include "engine/vector.hpp"

#include <cstdint>
#include <map>
#include <vector>

namespace engine::lightwave {
struct Polygon_LWO2;

struct PointList_LWO2 {
    std::vector<Vector3<float>> points;
    std::int32_t count = 0;

    void resize(std::int32_t new_count);
    void triangulate_polygon(Polygon_LWO2 const* polygon, std::vector<std::int32_t>* triangles) const;
    Vector3<float> scaled_point(std::int32_t index, float scale) const;
};
}
