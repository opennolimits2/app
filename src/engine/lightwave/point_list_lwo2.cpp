#include "engine/lightwave/point_list_lwo2.hpp"

#include "engine/angle.hpp"
#include "engine/bounding_volume.hpp"
#include "engine/intersection.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/lightwave/lightwave_conversion.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/scalar_math.hpp"
#include "engine/scene_model_loading.hpp"
#include "engine/vector.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

namespace engine::lightwave {
void PointList_LWO2::triangulate_polygon(Polygon_LWO2 const* polygon, std::vector<std::int32_t>* triangles) const {
    auto const vertex_count = polygon->vertex_count;
    if (vertex_count <= 2) {
        triangles->clear();
        return;
    }
    auto const* vertices = polygon->vertices.data();
    if (vertex_count == 3) {
        triangles->resize(3);
        (*triangles)[0] = vertices[0];
        (*triangles)[1] = vertices[1];
        (*triangles)[2] = vertices[2];
        return;
    }
    triangles->clear();
    auto const& positions = points;
    auto const last = positions[vertices[vertex_count - 1]];
    auto const first = positions[vertices[0]];
    auto const second = positions[vertices[1]];
    Vector3<float> normal;
    triangle_normal(last, first, second, normal);
    std::vector<std::int32_t> remaining;
    remaining.reserve(static_cast<std::uint32_t>(vertex_count));
    for (std::uint64_t index = 0; index != static_cast<std::uint32_t>(vertex_count); ++index) {
        remaining.push_back(vertices[index]);
    }
    while (remaining.size() >= 3) {
        auto clipped = false;
        std::uint64_t index = 0;
        do {
            auto const size = remaining.size();
            auto const next = index + 1;
            auto const corner_a = remaining[index];
            auto const corner_b = remaining[next % size];
            auto const corner_c = remaining[(index + 2) % size];
            auto const point_a = positions[corner_a];
            auto const point_b = positions[corner_b];
            auto const point_c = positions[corner_c];
            Plane<float> plane;
            plane.set_from_points(point_a, point_b, point_c, true);
            auto blocked = !(dot(normal, plane.normal) > 0);
            for (auto iterator = remaining.begin(); !blocked && iterator != remaining.end(); ++iterator) {
                auto const corner = *iterator;
                if (corner == corner_a || corner == corner_b || corner == corner_c) {
                    continue;
                }
                auto const& point = positions[corner];
                auto const distance = plane.offset + dot(plane.normal, point);
                auto const projected = point - plane.normal * distance;
                blocked = triangle_contains_point(point_a, point_b, point_c, projected);
            }
            if (!blocked) {
                triangles->push_back(corner_a);
                triangles->push_back(corner_b);
                triangles->push_back(corner_c);
                remaining.erase(remaining.begin() + static_cast<std::ptrdiff_t>(next % size));
                clipped = true;
                break;
            }
            index = next;
        } while (remaining.size() >= 3 && index < remaining.size());
        if (!clipped) {
            return;
        }
    }
}
}

namespace engine {
Vector3<float> lightwave::PointList_LWO2::scaled_point(std::int32_t index, float scale) const {
    auto const& point = points[index];
    return {.x = point.x * scale, .y = point.y * scale, .z = -point.z * scale};
}
}

namespace engine::lightwave {
void PointList_LWO2::resize(std::int32_t new_count) {
    if (count == new_count) {
        return;
    }
    points.clear();
    count = 0;
    if (new_count == 0) {
        return;
    }
    points.resize(static_cast<std::size_t>(static_cast<std::int64_t>(new_count)));
    count = new_count;
}
}
