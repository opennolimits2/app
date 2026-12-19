#include "nolimits/station_wall_graph.hpp"

#include "engine/allege.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/final_render_station_building.hpp"
#include "nolimits/support_free_nodes.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {

std::int32_t WallGraph::add_point(engine::Vector3<float> const& position, bool has_post) {
    auto const index = points.size();
    ASSERT(index < std::size_t(UINT32_MAX));
    points.push_back({.position = position, .has_post = has_post});
    return static_cast<std::int32_t>(index);
}

void WallGraph::add_edge(std::int32_t first, std::int32_t second) {
    edges.push_back({.first = first, .second = second});
}

void WallGraph::subdivide_edges(float maximum_length) {
    for (auto remaining = edges.size(); remaining != 0; --remaining) {
        auto const edge_index = remaining - 1;
        auto const first = edges[edge_index].first;
        auto const second = edges[edge_index].second;
        auto const start = points[first].position;
        auto const end = points[second].position;
        auto const delta = end - start;
        auto length = std::sqrt(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z);
        engine::Vector3<float> direction;
        if (length < 0x1p-22f) {
            length = 0.0f;
        } else {
            direction = delta * (1.0f / length);
        }
        if (!(length > maximum_length)) {
            continue;
        }
        auto const count = engine::saturating_truncation(std::ceil(length / maximum_length));
        if (count < 2) {
            continue;
        }
        auto const step = length / static_cast<float>(count);
        auto distance = step;
        auto previous = first;
        for (std::int32_t index = 0; index != count; ++index) {
            if (index >= count - 1) {
                add_edge(previous, second);
            } else {
                ASSERT(points.size() < std::size_t(INT32_MAX - 1));
                auto const position = start + direction * distance;
                auto const created = static_cast<std::int32_t>(points.size());
                points.push_back({.position = position, .has_post = true});
                if (index == 0) {
                    edges[edge_index].second = created;
                } else {
                    add_edge(previous, created);
                }
                previous = created;
            }
            distance = step + distance;
        }
    }
}

bool WallGraph::is_single_edge_end(std::int32_t index) const {
    if (!points.data()[index].has_post) {
        return false;
    }
    std::size_t count = 0;
    for (auto const& edge : edges) {
        count += edge.first == index ? 1 : 0;
        count += edge.second == index ? 1 : 0;
        if (count > 1) {
            break;
        }
    }
    return count == 1;
}
}
