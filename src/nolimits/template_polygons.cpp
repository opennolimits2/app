#include "nolimits/creation_mesh_template.hpp"

#include "engine/allege.hpp"
#include "engine/triangle_strip.hpp"
#include "nolimits/template_corner_access.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace nolimits {

namespace {

constexpr std::uint64_t MAXIMUM_STRIP_SIZE = 0x2aaaaaaa;
constexpr std::int32_t MISSING_CORNER = -1;

TemplatePolygon& polygon_at(TemplatePolygons const& polygons, std::size_t index) {
    ASSERT_VECTOR_INDEX(index, polygons.size());
    return *polygons[index];
}

void erase_polygon(TemplatePolygons& polygons, std::size_t index) {
    ASSERT_VECTOR_INDEX(index, polygons.size());
    polygons.erase(polygons.begin() + static_cast<std::ptrdiff_t>(index));
}

bool is_member(std::int32_t value, std::array<std::int32_t, 3> const& set) {
    return value == set[0] || value == set[1] || value == set[2];
}

bool shares_edge(std::int32_t first, std::int32_t second, std::int32_t third, std::array<std::int32_t, 3> const& set) {
    auto found = first;
    if (is_member(first, set) && first != MISSING_CORNER) {
        if (second != first && is_member(second, set)) {
            return true;
        }
    } else {
        if (second == MISSING_CORNER) {
            return false;
        }
        if (!is_member(second, set)) {
            return false;
        }
        found = second;
    }
    if (third == found) {
        return false;
    }
    return is_member(third, set);
}

void append_strip_triangle(TemplatePolygon& polygon, std::int32_t const* indices, std::uint64_t position) {
    auto& corners = polygon.corners;
    if ((position & 1) == 0) {
        corners.push_back(indices[position - 2]);
        corners.push_back(indices[position - 1]);
        corners.push_back(indices[position]);
        return;
    }
    corners.push_back(indices[position]);
    corners.push_back(indices[position - 1]);
    corners.push_back(indices[position - 2]);
}

void add_strip_polygon(TemplatePolygons& polygons, engine::TriangleStrip const& strip) {
    auto polygon = std::make_unique<TemplatePolygon>();
    polygon->material = decltype(polygon->material)::retained(strip.material.get());
    auto const size = static_cast<std::uint64_t>(strip.indices.size());
    auto const count = size < MAXIMUM_STRIP_SIZE ? size : MAXIMUM_STRIP_SIZE;
    if (count >= 3) {
        polygon->corners.reserve(count * 3 - 6);
        for (std::uint64_t position = 2; position != count; ++position) {
            append_strip_triangle(*polygon, strip.indices.data(), position);
        }
    }
    polygons.push_back(std::move(polygon));
}

std::array<std::int32_t, 3> leading_triangle(std::vector<std::int32_t> const& corners) {
    return {template_corner_at(corners, 0), template_corner_at(corners, 1), template_corner_at(corners, 2)};
}

void prepend_corners(TemplatePolygon& destination, TemplatePolygon const& source) {
    auto const source_size = source.corners.size();
    destination.corners.reserve(destination.corners.size() + source_size);
    auto const iterations = source_size > 1 ? source_size : 1;
    for (std::size_t index = 0; index != iterations; ++index) {
        auto const value = template_corner_at(source.corners, index);
        ASSERT(index <= destination.corners.size());
        destination.corners.insert(destination.corners.begin() + static_cast<std::ptrdiff_t>(index), value);
    }
}

void merge_strip_ends(TemplatePolygons& polygons, std::uint32_t polygon_count) {
    auto upper = static_cast<std::uint64_t>(polygon_count);
    auto start = polygon_count - 2;
    for (;;) {
        auto const index = upper - 1;
        auto const polygon_index = index & 0xffffffff;
        auto& first = polygon_at(polygons, polygon_index);
        auto const first_size = first.corners.size();
        if (first_size >= 3) {
            auto const first_tail = std::array<std::int32_t, 3>{template_corner_at(first.corners, first_size - 3), template_corner_at(first.corners, first_size - 2),
                                                                   template_corner_at(first.corners, first_size - 1)};
            auto const first_head = leading_triangle(first.corners);
            for (std::uint64_t position = start;;) {
                auto& second = polygon_at(polygons, position);
                auto const second_size = second.corners.size();
                if (second_size >= 3 && first.material.get() == second.material.get()) {
                    auto const second_head = leading_triangle(second.corners);
                    auto merged = false;
                    if (shares_edge(first_tail[0], first_tail[1], first_tail[2], second_head)) {
                        prepend_corners(second, first);
                        merged = true;
                    } else {
                        auto const second_tail = std::array<std::int32_t, 3>{template_corner_at(second.corners, second_size - 3),
                                                                               template_corner_at(second.corners, second_size - 2),
                                                                               template_corner_at(second.corners, second_size - 1)};
                        if (shares_edge(second_tail[0], second_tail[1], second_tail[2], first_head)) {
                            second.append_corners(first);
                            merged = true;
                        }
                    }
                    if (merged) {
                        erase_polygon(polygons, polygon_index);
                        break;
                    }
                }
                --position;
                if (static_cast<std::int32_t>(static_cast<std::uint32_t>(position) + 1) <= 0) {
                    break;
                }
            }
        }
        start = start - 1;
        auto const finished = static_cast<std::int64_t>(upper) <= 2;
        upper = index;
        if (finished) {
            return;
        }
    }
}

bool merge_with_neighbor(TemplatePolygons& polygons, std::uint64_t polygon_index, std::uint32_t first_neighbor) {
    auto& first = polygon_at(polygons, polygon_index);
    auto const first_size = first.corners.size();
    if (first_size < 3) {
        return false;
    }
    auto const first_triangles = std::max<std::size_t>(first_size / 3, 1);
    for (std::size_t first_triangle = 0; first_triangle != first_triangles; ++first_triangle) {
        auto const base = first_triangle * 3;
        auto const triangle = std::array<std::int32_t, 3>{template_corner_at(first.corners, base), template_corner_at(first.corners, base + 1),
                                                           template_corner_at(first.corners, base + 2)};
        for (std::uint32_t position = first_neighbor;;) {
            auto& second = polygon_at(polygons, position);
            auto const second_size = second.corners.size();
            if (first.material.get() == second.material.get() && second_size >= 3) {
                auto const second_triangles = std::max<std::size_t>(second_size / 3, 1);
                for (std::size_t second_triangle = 0; second_triangle != second_triangles; ++second_triangle) {
                    auto const offset = second_triangle * 3;
                    auto const candidate_first = template_corner_at(second.corners, offset);
                    auto const candidate_second = template_corner_at(second.corners, offset + 1);
                    auto const candidate_third = template_corner_at(second.corners, offset + 2);
                    if (shares_edge(candidate_first, candidate_second, candidate_third, triangle)) {
                        second.append_corners(first);
                        erase_polygon(polygons, polygon_index);
                        return true;
                    }
                }
            }
            auto const current = position;
            --position;
            if (static_cast<std::int32_t>(current) <= 0) {
                break;
            }
        }
    }
    return false;
}

void merge_edge_neighbors(TemplatePolygons& polygons, std::uint32_t polygon_count) {
    auto upper = static_cast<std::uint64_t>(polygon_count);
    for (;;) {
        auto const index = upper - 1;
        merge_with_neighbor(polygons, index & 0xffffffff, static_cast<std::uint32_t>(upper) - 2);
        auto const finished = static_cast<std::int64_t>(upper) <= 2;
        upper = index;
        if (finished) {
            return;
        }
    }
}

void merge_polygons(TemplatePolygons& polygons) {
    auto const count = static_cast<std::uint32_t>(polygons.size());
    if (static_cast<std::int32_t>(count) < 2) {
        return;
    }
    merge_strip_ends(polygons, count);
    auto const remaining = static_cast<std::uint32_t>(polygons.size());
    if (static_cast<std::int32_t>(remaining) < 2) {
        return;
    }
    merge_edge_neighbors(polygons, remaining);
}

}

std::unique_ptr<TemplatePolygons> build_template_polygons(std::vector<engine::StandardFace>* triangles) {
    auto polygons = std::make_unique<TemplatePolygons>();
    auto const strips = engine::build_triangle_strips(triangles);
    if (strips != nullptr) {
        for (auto const& entry : strips->strips) {
            add_strip_polygon(*polygons, *entry);
        }
    }
    merge_polygons(*polygons);
    return polygons;
}

}
