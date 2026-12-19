#include "engine/polygon_triangulation.hpp"

#include "engine/intersection.hpp"
#include "engine/linear_algebra.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {

namespace {

constexpr float NORMAL_LENGTH_THRESHOLD = 0x1p-22f;
constexpr float FLAT_COMPONENT = 0;
constexpr std::size_t NO_EAR = ~std::size_t{0};

float cross_term(float first, float second, float third, float fourth) {
    return first * second + third * -fourth;
}

bool between(float first, float middle, float last) {
    if (first <= middle && middle <= last) {
        return true;
    }
    return first >= middle && middle >= last;
}

bool lies_on_segment(Vector2<float> const& point, Vector2<float> const& start, Vector2<float> const& end) {
    if (start.x == end.x) {
        return between(start.y, point.y, end.y);
    }
    return between(start.x, point.x, end.x);
}

}

void triangulate_polygon(float const* positions, std::size_t count, std::size_t stride, std::vector<std::uint64_t>& triangles) {
    triangles.clear();
    if (count == 3) {
        triangles.resize(3);
        triangles[0] = 0;
        triangles[1] = 1;
        triangles[2] = 2;
        return;
    }
    if (count < 4) {
        return;
    }
    auto const* const bytes = reinterpret_cast<std::byte const*>(positions);
    auto const position_at = [&](std::size_t index) {
        auto const* const components = reinterpret_cast<float const*>(bytes + index * stride);
        return Vector3<float>{.x = components[0], .y = components[1], .z = components[2]};
    };
    Vector3<float> normal;
    for (std::size_t index = 0; index != count; ++index) {
        auto const current = position_at(index);
        auto const next = position_at(count - 1 == index ? 0 : index + 1);
        normal.x += (current.y - next.y) * (current.z + next.z);
        normal.y += (current.z - next.z) * (current.x + next.x);
        normal.z += (current.x - next.x) * (current.y + next.y);
    }
    auto const normal_length = length(normal);
    if (normal_length < NORMAL_LENGTH_THRESHOLD) {
        return;
    }
    auto const normal_reciprocal = 1.0f / normal_length;
    normal = {.x = normal.x * normal_reciprocal, .y = normal.y * normal_reciprocal, .z = normal.z * normal_reciprocal};
    if (!(normal_length >= NORMAL_LENGTH_THRESHOLD)) {
        return;
    }
    Vector3<float> tangent;
    perpendicular(normal, true, tangent);
    auto const tangent_length = length(tangent);
    if (!(tangent_length < NORMAL_LENGTH_THRESHOLD)) {
        auto const tangent_reciprocal = 1.0f / tangent_length;
        tangent = {.x = tangent.x * tangent_reciprocal, .y = tangent.y * tangent_reciprocal, .z = tangent.z * tangent_reciprocal};
    } else {
        tangent = {.x = 0, .y = 0, .z = 0};
    }
    Vector3<float> bitangent;
    cross_dispatched(normal, tangent, bitangent);
    std::vector<Vector2<float>> projected(count);
    std::vector<std::uint64_t> indices;
    indices.resize(count);
    for (std::size_t index = 0; index != count; ++index) {
        auto const point = position_at(index);
        projected[index] = {.x = dot(point, tangent), .y = dot(point, bitangent)};
        indices[index] = index;
    }
    auto const edge_touches_diagonal = [](Vector2<float> const& edge_start, Vector2<float> const& edge_end, Vector2<float> const& diagonal_start,
                                          Vector2<float> const& diagonal_end) {
        auto const diagonal_x = diagonal_end.x - diagonal_start.x;
        auto const diagonal_y = diagonal_end.y - diagonal_start.y;
        auto const start_side = cross_term(diagonal_x, edge_start.y - diagonal_start.y, diagonal_y, edge_start.x - diagonal_start.x);
        auto const end_side = cross_term(diagonal_x, edge_end.y - diagonal_start.y, diagonal_y, edge_end.x - diagonal_start.x);
        auto const diagonal_start_side = cross_term(edge_end.x - edge_start.x, diagonal_start.y - edge_start.y, edge_end.y - edge_start.y,
                                                    diagonal_start.x - edge_start.x);
        auto const diagonal_end_side = cross_term(edge_end.x - edge_start.x, diagonal_end.y - edge_start.y, edge_end.y - edge_start.y,
                                                  diagonal_end.x - edge_start.x);
        if (start_side == 0) {
            if (lies_on_segment(edge_start, diagonal_start, diagonal_end)) {
                return true;
            }
        } else if (end_side != 0 && diagonal_start_side != 0 && diagonal_end_side != 0) {
            if ((start_side > 0) != (end_side > 0) && (diagonal_start_side > 0) != (diagonal_end_side > 0)) {
                return true;
            }
        }
        if (end_side == 0 && lies_on_segment(edge_end, diagonal_start, diagonal_end)) {
            return true;
        }
        if (diagonal_start_side == 0 && lies_on_segment(diagonal_start, edge_start, edge_end)) {
            return true;
        }
        return diagonal_end_side == 0 && lies_on_segment(diagonal_end, edge_start, edge_end);
    };
    for (auto remaining = count; remaining >= 4; --remaining) {
        auto best_distance = 0.0f;
        auto best_index = NO_EAR;
        for (std::size_t index = 0; index != remaining; ++index) {
            auto const next_wrap = index + 1 < remaining ? 0 : remaining;
            auto const after_wrap = index + 2 < remaining ? 0 : remaining;
            auto const after_index = index - after_wrap + 2;
            auto const* const data = projected.data();
            auto const& previous = data[(index == 0 ? remaining : index) - 1];
            auto const& current = data[index];
            auto const& next = data[index - next_wrap + 1];
            auto const& after = data[after_index];
            auto const previous_side = cross_term(current.x - previous.x, next.y - previous.y, current.y - previous.y, next.x - previous.x);
            auto const diagonal_x = after.x - current.x;
            auto const diagonal_y = after.y - current.y;
            if (previous_side >= 0) {
                auto const reflex = cross_term(diagonal_x, previous.y - current.y, diagonal_y, previous.x - current.x);
                if (!(reflex > 0)) {
                    continue;
                }
                auto const closing = cross_term(current.x - after.x, next.y - after.y, current.y - after.y, next.x - after.x);
                if (!(closing > 0)) {
                    continue;
                }
            } else {
                auto const convex = cross_term(diagonal_x, next.y - current.y, diagonal_y, next.x - current.x);
                if (convex >= 0) {
                    auto const closing = cross_term(current.x - after.x, previous.y - after.y, current.y - after.y, previous.x - after.x);
                    if (closing >= 0) {
                        continue;
                    }
                }
            }
            auto touched = false;
            for (std::size_t edge = 0; edge != remaining; ++edge) {
                auto const edge_wrap = edge + 1 < remaining ? 0 : remaining;
                if (edge == after_index || edge == index || edge == index + edge_wrap - 1 || edge == index - after_wrap + edge_wrap + 1) {
                    continue;
                }
                if (edge_touches_diagonal(data[edge], data[edge - edge_wrap + 1], current, after)) {
                    touched = true;
                    break;
                }
            }
            if (touched) {
                continue;
            }
            Vector3<float> const tip{.x = next.x, .y = next.y, .z = 0};
            Vector3<float> const base{.x = current.x, .y = current.y, .z = 0};
            auto const diagonal_length = std::sqrt(diagonal_x * diagonal_x + diagonal_y * diagonal_y + FLAT_COMPONENT);
            Vector3<float> direction;
            if (!(diagonal_length < NORMAL_LENGTH_THRESHOLD)) {
                auto const reciprocal = 1.0f / diagonal_length;
                direction = {.x = diagonal_x * reciprocal, .y = diagonal_y * reciprocal, .z = reciprocal * FLAT_COMPONENT};
            } else {
                direction = {.x = 0, .y = 0, .z = 0};
            }
            float parameter;
            auto const distance = squared_distance_to_segment(tip, base, direction, parameter);
            if (distance > best_distance || best_index == NO_EAR) {
                best_distance = distance;
                best_index = index + 1 - next_wrap;
            }
        }
        if (best_index == NO_EAR) {
            break;
        }
        if (best_index < remaining && projected.size() == remaining && indices.size() == remaining) {
            auto const next_wrap = best_index + 1 < remaining ? 0 : remaining;
            auto const previous_slot = best_index == 0 ? remaining : best_index;
            triangles.push_back(indices[best_index]);
            triangles.push_back(indices[best_index - next_wrap + 1]);
            triangles.push_back(indices[previous_slot - 1]);
            projected.erase(projected.begin() + static_cast<std::ptrdiff_t>(best_index));
            indices.erase(indices.begin() + static_cast<std::ptrdiff_t>(best_index));
        }
    }
    if (indices.size() == 3) {
        triangles.push_back(indices[0]);
        triangles.push_back(indices[1]);
        triangles.push_back(indices[2]);
    }
}

}
