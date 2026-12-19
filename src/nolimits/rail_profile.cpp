#include "nolimits/rail_profile.hpp"

#include "engine/allege.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/final_render.hpp"
#include "nolimits/final_render_element.hpp"
#include "nolimits/final_render_profiles.hpp"
#include "nolimits/profile_point.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace nolimits {
namespace {
constexpr auto SMALLEST_EXTENT = 0x1p-22f;
}

std::int32_t RailProfile::add_point(engine::Vector2<float> const& position, engine::Vector2<float> const& mapped_position, float texture_coordinate) {
    auto const index = static_cast<std::int32_t>(points.size());
    points.emplace_back(ProfilePoint{.position = position, .texture_coordinate = texture_coordinate, .mapped_position = mapped_position});
    return index;
}

void RailProfile::add_triangle(std::int32_t first, std::int32_t second, std::int32_t third) {
    ASSERT(static_cast<std::size_t>(first) < points.size());
    ASSERT(static_cast<std::size_t>(second) < points.size());
    ASSERT(static_cast<std::size_t>(third) < points.size());
    triangles.emplace_back(ProfileTriangle{first, second, third});
}

void RailProfile::add_quad(std::int32_t first, std::int32_t second, std::int32_t third, std::int32_t fourth) {
    add_triangle(first, second, third);
    add_triangle(first, third, fourth);
}

void RailProfile::set_point_normal(std::int32_t index, engine::Vector2<float> const& normal) {
    ASSERT(static_cast<std::size_t>(index) < points.size());
    auto& point = points[static_cast<std::size_t>(index)];
    point.has_normal = true;
    auto const length = std::sqrt(normal.x * normal.x + normal.y * normal.y);
    if (length < SMALLEST_EXTENT) {
        point.normal = {};
        return;
    }
    auto const inverse = 1.0F / length;
    point.normal = {.x = normal.x * inverse, .y = normal.y * inverse};
}

void RailProfile::translate(engine::Vector2<float> const& offset) {
    for (auto& point : points) {
        point.position.x = point.position.x + offset.x;
        point.position.y = point.position.y + offset.y;
    }
}

double RailProfile::closed_length() const {
    auto const count = points.size();
    double length = 0;
    if (count < 2) {
        return length;
    }
    for (std::size_t index = 0; index < count; ++index) {
        auto const& current = points[index].position;
        auto const& previous = points[index == 0 ? count - 1 : index - 1].position;
        auto const offset_x = current.x - previous.x;
        auto const offset_y = current.y - previous.y;
        length += static_cast<double>(std::sqrt(offset_x * offset_x + offset_y * offset_y));
    }
    return length;
}

void RailProfile::mirror() {
    auto const count = points.size();
    if (count < 2) {
        return;
    }
    ASSERT(count <= 0x7ffffffd);
    for (auto& point : points) {
        point.position.x = -point.position.x;
        if (point.has_normal) {
            point.normal.x = -point.normal.x;
        }
    }
    std::swap(points[0].texture_coordinate, closing_texture_coordinate);
    for (std::size_t index = 1; index < count / 2; ++index) {
        std::swap(points[index], points[count - index]);
    }
    auto const vertex_count = static_cast<std::int32_t>(count);
    for (auto& triangle : triangles) {
        auto const first = triangle[0];
        auto const third = triangle[2];
        triangle[0] = third;
        triangle[2] = first;
        if (third != 0) {
            triangle[0] = vertex_count - third;
        }
        if (triangle[1] != 0) {
            triangle[1] = vertex_count - triangle[1];
        }
        if (first != 0) {
            triangle[2] = vertex_count - first;
        }
    }
}

void RailProfile::map_positions(engine::Vector2<float> const& from, engine::Vector2<float> const& to) {
    auto* const first = points.data();
    auto* const last = first + points.size();
    if (first == last) {
        return;
    }
    auto minimum = first->position;
    auto maximum = minimum;
    for (auto* point = first + 1; point != last; ++point) {
        auto const& position = point->position;
        if (minimum.x > position.x) {
            minimum.x = position.x;
        }
        if (position.x > maximum.x) {
            maximum.x = position.x;
        }
        if (minimum.y > position.y) {
            minimum.y = position.y;
        }
        if (position.y > maximum.y) {
            maximum.y = position.y;
        }
    }
    auto const extent_x = maximum.x - minimum.x;
    auto const extent_y = maximum.y - minimum.y;
    for (auto* point = first; point != last; ++point) {
        auto const scaled_x = (point->position.x - minimum.x) / extent_x;
        auto const scaled_y = (point->position.y - minimum.y) / extent_y;
        auto const fraction_x = extent_x >= SMALLEST_EXTENT ? scaled_x : 0.0f;
        auto const fraction_y = extent_y >= SMALLEST_EXTENT ? scaled_y : 0.0f;
        point->mapped_position.x = (1 - fraction_x) * from.x + to.x * fraction_x;
        point->mapped_position.y = (1 - fraction_y) * from.y + to.y * fraction_y;
    }
}

void RailProfile::assign_texture_coordinates(float texture_length, std::int32_t repeat_count) {
    auto const count = points.size();
    ASSERT(count > 1);
    auto const repeats = static_cast<float>(repeat_count);
    auto scale = texture_length;
    if (repeat_count >= 1) {
        scale = static_cast<float>(engine::round_to_integer(repeats * texture_length)) / repeats;
    }
    closing_texture_coordinate = scale;
    auto* const first = points.data();
    double total = 0;
    for (std::size_t index = 0; index < count; ++index) {
        auto const& previous = first[(index == 0 ? count : index) - 1];
        total += static_cast<double>(previous.segment_length(first[index]));
    }
    auto const length = static_cast<double>(texture_length);
    first[0].texture_coordinate = 0;
    double travelled = 0;
    for (std::size_t index = 1; index < count; ++index) {
        travelled += static_cast<double>(first[index - 1].segment_length(first[index]));
        auto const coordinate = static_cast<float>(travelled / total * length);
        first[index].texture_coordinate = repeat_count > 0 ? static_cast<float>(engine::round_to_integer(repeats * coordinate)) / repeats : coordinate;
    }
}

void RailProfile::prepare_edges(bool mirrored, bool flipped) {
    ASSERT(vertices.empty());
    if (mirrored) {
        mirror();
    }
    forward_winding = mirrored == flipped;
    auto const count = points.size();
    ASSERT(count >= 2);
    edges.resize(count);
    vertices.reserve(count + 1);
    std::int32_t previous_vertex = -1;
    for (std::size_t index = 0; index < count; ++index) {
        auto const& current = points[index];
        auto const closing = index == count - 1;
        auto const& next = points[closing ? 0 : index + 1];
        auto const delta_x = next.position.x - current.position.x;
        auto const delta_y = next.position.y - current.position.y;
        auto const length = std::sqrt(delta_y * delta_y + delta_x * delta_x);
        engine::Vector2<float> edge_normal{};
        if (!(length < SMALLEST_EXTENT)) {
            auto const inverse = 1 / length;
            edge_normal = {.x = -delta_y * inverse, .y = delta_x * inverse};
        }
        if (previous_vertex == -1 || !current.has_normal) {
            previous_vertex = static_cast<std::int32_t>(vertices.size());
            vertices.push_back({.position = current.position,
                                .normal = current.has_normal ? current.normal : edge_normal,
                                .texture_coordinate = current.texture_coordinate});
        }
        edges[index].first_vertex = previous_vertex;
        previous_vertex = static_cast<std::int32_t>(vertices.size());
        vertices.push_back({.position = next.position,
                            .normal = next.has_normal ? next.normal : edge_normal,
                            .texture_coordinate = closing ? closing_texture_coordinate : next.texture_coordinate});
        edges[index].second_vertex = previous_vertex;
    }
}

void RailProfile::build_rail_road_render_rail(double width, double scale, bool mirrors_profile) {
    auto const first_inset = static_cast<float>(scale * 0x1.311f16p-5);
    auto const first_inset_double = static_cast<double>(first_inset);
    auto const first_x = static_cast<float>(width - first_inset_double);
    auto const base_y = static_cast<float>(scale * 0.0);
    add_point({.x = first_x, .y = base_y}, {.x = 0.0f, .y = 0.0f}, 0.0f);
    auto const second_x = static_cast<float>(first_inset_double + width);
    add_point({.x = second_x, .y = base_y}, {.x = 0.0f, .y = 0.0f}, 0.0f);
    auto const third_y = static_cast<float>(scale * -0x1.4ea63ap-5);
    add_point({.x = second_x, .y = third_y}, {.x = 0.0f, .y = 0.0f}, 0.0f);
    auto const second_inset = static_cast<float>(scale * 0x1.1397f4p-7);
    auto const second_inset_double = static_cast<double>(second_inset);
    auto const fourth_x = static_cast<float>(second_inset_double + width);
    auto const fourth_y = static_cast<float>(scale * -0x1.b1135ap-5);
    add_point({.x = fourth_x, .y = fourth_y}, {.x = 0.0f, .y = 0.0f}, 0.0f);
    auto const third_inset = static_cast<float>(scale * 0x1.89b48p-7);
    auto const third_inset_double = static_cast<double>(third_inset);
    auto const fifth_x = static_cast<float>(third_inset_double + width);
    auto const fifth_y = static_cast<float>(scale * -0x1.112206p-3);
    add_point({.x = fifth_x, .y = fifth_y}, {.x = 0.0f, .y = 0.0f}, 0.0f);
    auto const fourth_inset = static_cast<float>(scale * 0x1.1883cep-4);
    auto const fourth_inset_double = static_cast<double>(fourth_inset);
    auto const sixth_x = static_cast<float>(fourth_inset_double + width);
    auto const sixth_y = static_cast<float>(scale * -0x1.311f16p-3);
    add_point({.x = sixth_x, .y = sixth_y}, {.x = 0.0f, .y = 0.0f}, 0.0f);
    auto const seventh_y = static_cast<float>(scale * -0x1.49ba5ep-3);
    add_point({.x = sixth_x, .y = seventh_y}, {.x = 0.0f, .y = 0.0f}, 0.0f);
    auto const eighth_x = static_cast<float>(width - fourth_inset_double);
    add_point({.x = eighth_x, .y = seventh_y}, {.x = 0.0f, .y = 0.0f}, 0.0f);
    add_point({.x = eighth_x, .y = sixth_y}, {.x = 0.0f, .y = 0.0f}, 0.0f);
    auto const ninth_x = static_cast<float>(width - third_inset_double);
    add_point({.x = ninth_x, .y = fifth_y}, {.x = 0.0f, .y = 0.0f}, 0.0f);
    auto const tenth_x = static_cast<float>(width - second_inset_double);
    add_point({.x = tenth_x, .y = fourth_y}, {.x = 0.0f, .y = 0.0f}, 0.0f);
    add_point({.x = first_x, .y = third_y}, {.x = 0.0f, .y = 0.0f}, 0.0f);
    add_triangle(0, 3, 1);
    add_triangle(1, 3, 2);
    add_triangle(0, 0xb, 0xa);
    add_triangle(0, 0xa, 3);
    add_triangle(0xa, 9, 4);
    add_triangle(0xa, 4, 3);
    add_triangle(9, 8, 7);
    add_triangle(9, 7, 6);
    add_triangle(4, 9, 6);
    add_triangle(5, 4, 6);
    closing_texture_coordinate = 1.0f;
    assign_texture_coordinates(0.5f, 0);
    prepare_edges(mirrors_profile, false);
}
}
