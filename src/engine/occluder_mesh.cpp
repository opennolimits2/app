#include "engine/occlusion_culling.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/exact_vector3_order.hpp"
#include "engine/face_list.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/material.hpp"
#include "engine/mesh_conversion.hpp"
#include "engine/model.hpp"
#include "engine/renderer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace engine {
namespace {
constexpr std::size_t MAXIMUM_VERTEX_INDICES = 0x7ffffffd;

constexpr std::uint32_t POSITION_ALIGNMENT = 0x10;

constexpr float MINIMUM_ALIGNMENT = 0.98f;

struct BuildScope {
    IntrusivePointer<RefObject> material;
    std::vector<OccluderTriangle> triangles;
    std::vector<OccluderQuad> quads;
    Vector3Indices indices;
};

enum class TriangleMatch { Different, SameOrientation, ReversedOrientation };

TriangleMatch compare_triangles(OccluderTriangle const& first, OccluderTriangle const& second) {
    auto const& a = first.indices;
    auto const& b = second.indices;
    for (std::size_t shift = 0; shift < 3; ++shift) {
        if (a[0] == b[shift] && a[1] == b[(shift + 1) % 3] && a[2] == b[(shift + 2) % 3]) {
            return TriangleMatch::SameOrientation;
        }
    }
    for (std::size_t shift = 0; shift < 3; ++shift) {
        if (a[0] == b[(shift + 2) % 3] && a[1] == b[(shift + 1) % 3] && a[2] == b[shift]) {
            return TriangleMatch::ReversedOrientation;
        }
    }
    return TriangleMatch::Different;
}

void erase_triangle(std::vector<OccluderTriangle>& triangles, std::size_t index) {
    triangles.erase(triangles.begin() + static_cast<std::ptrdiff_t>(index));
}

void remove_duplicate_triangles(std::vector<OccluderTriangle>& triangles) {
    for (std::size_t first = 0; triangles.size() - first > 1; ++first) {
        for (auto second = triangles.size() - 1; second > first; --second) {
            auto const match = compare_triangles(triangles[first], triangles[second]);
            if (match == TriangleMatch::Different) {
                continue;
            }
            if (match == TriangleMatch::ReversedOrientation) {
                triangles[first].double_sided = true;
            }
            erase_triangle(triangles, second);
        }
    }
}

void join_triangles(BuildScope& scope, std::vector<Vector3<float>> const& positions) {
    auto const join_into_quad = [](std::array<std::int32_t, 3> const& a, std::array<std::int32_t, 3> const& b, std::array<std::int32_t, 4>& quad) {
        if (a[0] == a[1] || b[0] == b[1] || a[0] == a[2] || b[0] == b[2]) {
            return false;
        }
        if (a[1] == a[2] || b[1] == b[2]) {
            return false;
        }
        for (std::size_t edge = 0; edge < 3; ++edge) {
            auto const start = a[edge];
            auto const end = a[(edge + 1) % 3];
            for (std::size_t other = 0; other < 3; ++other) {
                if (b[other] != end || b[(other + 1) % 3] != start) {
                    continue;
                }
                auto const extra = b[(other + 2) % 3];
                if (extra == a[0] || extra == a[1] || extra == a[2]) {
                    return false;
                }
                quad = {a[(edge + 1) % 3], a[(edge + 2) % 3], a[edge], extra};
                return true;
            }
        }
        return false;
    };
    auto const is_flat_convex_quad = [&positions](std::array<std::int32_t, 4> const& corners) {
        auto const& first = positions[static_cast<std::size_t>(corners[0])];
        auto const& second = positions[static_cast<std::size_t>(corners[1])];
        auto const& third = positions[static_cast<std::size_t>(corners[2])];
        auto const& fourth = positions[static_cast<std::size_t>(corners[3])];
        auto const first_normal = normalized_cross(second - third, second - first);
        auto const second_normal = normalized_cross(third - fourth, third - second);
        if (dot(first_normal, second_normal) < MINIMUM_ALIGNMENT) {
            return false;
        }
        auto const third_normal = normalized_cross(fourth - first, fourth - third);
        if (dot(second_normal, third_normal) < MINIMUM_ALIGNMENT) {
            return false;
        }
        auto const fourth_normal = normalized_cross(first - second, first - fourth);
        if (dot(third_normal, fourth_normal) < MINIMUM_ALIGNMENT) {
            return false;
        }
        return !(dot(fourth_normal, first_normal) < MINIMUM_ALIGNMENT);
    };
    auto& triangles = scope.triangles;
    for (std::size_t first = 0; triangles.size() - first > 1;) {
        auto const first_triangle = triangles[first];
        OccluderTriangle reversed = first_triangle;
        std::swap(reversed.indices[0], reversed.indices[2]);
        auto joined = false;
        for (auto second = first + 1; second < triangles.size(); ++second) {
            auto const& second_triangle = triangles[second];
            if (first_triangle.double_sided != second_triangle.double_sided) {
                continue;
            }
            OccluderQuad quad;
            auto found = join_into_quad(first_triangle.indices, second_triangle.indices, quad.indices);
            if (!found) {
                if (!first_triangle.double_sided) {
                    continue;
                }
                found = join_into_quad(reversed.indices, second_triangle.indices, quad.indices);
                if (!found) {
                    continue;
                }
            }
            if (!is_flat_convex_quad(quad.indices)) {
                continue;
            }
            quad.double_sided = first_triangle.double_sided;
            erase_triangle(triangles, second);
            erase_triangle(triangles, first);
            scope.quads.emplace_back(quad);
            joined = true;
            break;
        }
        if (!joined) {
            ++first;
        }
    }
}
}

bool OccluderMesh::build(MeshBase* mesh, Matrix4x3rm<float> const* transform, void const* identifier) {
    source_identifier = identifier;
    BuildScope scope{.indices = Vector3Indices(MAXIMUM_VERTEX_INDICES)};
    auto& indices = scope.indices;
    indices.values.reserve(static_cast<std::size_t>(static_cast<std::int64_t>(mesh->get_vertex_count())));
    auto const* const first_container = mesh->node_container();
    auto const triangle_total = static_cast<std::int32_t>(first_container->triangle_count());
    for (std::int64_t triangle_index = 0; triangle_total != 0 && triangle_index != static_cast<std::int64_t>(triangle_total); ++triangle_index) {
        auto const* const container = mesh->node_container();
        std::array<std::int32_t, 3> corners;
        container->triangle(static_cast<std::int32_t>(triangle_index), corners, &scope.material);
        if (scope.material.get() == nullptr) {
            continue;
        }
        auto const* const material = static_cast<Material const*>(scope.material.get());
        if (!material->is_occluder()) {
            continue;
        }
        auto const material_flags = static_cast<std::uint8_t>(material->flags);
        std::array<std::int32_t, 3> ids;
        for (std::size_t corner = 0; corner < 3; ++corner) {
            Vector3<float> position;
            mesh->get_vertex_position(corners[corner], &position);
            if (transform != nullptr) {
                Vector3<float> transformed;
                transform_point_matrix4x3rm_dispatched(*transform, position, transformed);
                position = transformed;
            }
            ids[corner] = static_cast<std::int32_t>(indices.index_or_add(position));
        }
        scope.triangles.push_back({.indices = ids, .double_sided = (material_flags >> 7) != 0});
    }
    if (scope.triangles.size() > 1) {
        remove_duplicate_triangles(scope.triangles);
        join_triangles(scope, indices.values);
    }
    if (!scope.triangles.empty()) {
        triangles = scope.triangles;
    }
    if (!scope.quads.empty()) {
        quads = scope.quads;
    }
    if (indices.values.begin() != indices.values.end()) {
        vertex_count = indices.values.size();
        if (vertex_count != 0) {
            positions = static_cast<Vector4<float>*>(allocate_aligned_elements(POSITION_ALIGNMENT, sizeof(Vector4<float>), vertex_count));
            for (std::size_t index = 0; index < vertex_count; ++index) {
                auto const& value = indices.values[index];
                const_cast<Vector4<float>*>(positions)[index] = {.x = value.x, .y = value.y, .z = value.z, .w = 1.0f};
            }
        }
    }
    return vertex_count != 0;
}
}
