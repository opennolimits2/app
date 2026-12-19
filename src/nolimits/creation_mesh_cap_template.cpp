#include "nolimits/cap_template.hpp"

#include "engine/allege.hpp"
#include "nolimits/creation_mesh.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <math.h>

namespace nolimits {
namespace {
constexpr std::int32_t MAX_SIDES = 12;
constexpr std::int32_t MAX_VERTICES = 24;

using Triangle = std::array<std::int32_t, 3>;

}

template <typename Element, std::size_t count>
void CapTemplate::write_elements(std::array<Element, count>& destination, std::size_t first, std::initializer_list<Element> values) {
    auto index = first;
    for (auto const& value : values) {
        destination[index++] = value;
    }
}

void CapTemplate::build(float width, float height, float thickness) {
    perimeter = 0;
    uses_triangle_fan = false;
    cap_vertex_count = 0;
    cap_triangle_count = 0;
    side_count = 0;
    circle_vertex_count = 0;
    auto const right = width * 0.5f;
    auto const top = height * 0.5f;
    switch (shape) {
    case SupportProfileShape::box:
    case SupportProfileShape::wooden:
    case SupportProfileShape::catwalk: {
        auto const left = -(width * 0.5f);
        auto const bottom = -(height * 0.5f);
        place_in_cap(0, {.x = left, .y = bottom}, {.x = -1.0f, .y = 0.0f});
        place(1, {.x = left, .y = top}, {.x = -1.0f, .y = 0.0f});
        place_in_cap(2, {.x = left, .y = top}, {.x = 0.0f, .y = 1.0f});
        place(3, {.x = right, .y = top}, {.x = 0.0f, .y = 1.0f});
        place_in_cap(4, {.x = right, .y = top}, {.x = 1.0f, .y = 0.0f});
        place(5, {.x = right, .y = bottom}, {.x = 1.0f, .y = 0.0f});
        place_in_cap(6, {.x = right, .y = bottom}, {.x = 0.0f, .y = -1.0f});
        place(7, {.x = left, .y = bottom}, {.x = 0.0f, .y = -1.0f});
        circle_vertex_count = 8;
        write_elements(side_first_vertices, 0, {0, 2, 4, 6});
        finish_fan(4);
        break;
    }
    case SupportProfileShape::i_beam: {
        auto const left = -(width * 0.5f);
        auto const bottom = -(height * 0.5f);
        auto const top_minus_thickness = top - thickness;
        auto const half_thickness = thickness * 0.5f;
        auto const thickness_minus_top = thickness - top;
        auto const negative_half_thickness = thickness * -0.5f;
        place_in_cap(0, {.x = left, .y = top}, {.x = 0.0f, .y = 1.0f});
        place(1, {.x = right, .y = top}, {.x = 0.0f, .y = 1.0f});
        place_in_cap(2, {.x = right, .y = top}, {.x = 1.0f, .y = 0.0f});
        place(3, {.x = right, .y = top_minus_thickness}, {.x = 1.0f, .y = 0.0f});
        place_in_cap(4, {.x = right, .y = top_minus_thickness}, {.x = 0.0f, .y = -1.0f});
        place(5, {.x = half_thickness, .y = top_minus_thickness}, {.x = 0.0f, .y = -1.0f});
        place_in_cap(6, {.x = half_thickness, .y = top_minus_thickness}, {.x = 1.0f, .y = 0.0f});
        place(7, {.x = half_thickness, .y = thickness_minus_top}, {.x = 1.0f, .y = 0.0f});
        place_in_cap(8, {.x = half_thickness, .y = thickness_minus_top}, {.x = 0.0f, .y = 1.0f});
        place(9, {.x = right, .y = thickness_minus_top}, {.x = 0.0f, .y = 1.0f});
        place_in_cap(10, {.x = right, .y = thickness_minus_top}, {.x = 1.0f, .y = 0.0f});
        place(11, {.x = right, .y = bottom}, {.x = 1.0f, .y = 0.0f});
        place_in_cap(12, {.x = right, .y = bottom}, {.x = 0.0f, .y = -1.0f});
        place(13, {.x = left, .y = bottom}, {.x = 0.0f, .y = -1.0f});
        place_in_cap(14, {.x = left, .y = bottom}, {.x = -1.0f, .y = 0.0f});
        place(15, {.x = left, .y = thickness_minus_top}, {.x = -1.0f, .y = 0.0f});
        place_in_cap(16, {.x = left, .y = thickness_minus_top}, {.x = 0.0f, .y = 1.0f});
        place(17, {.x = negative_half_thickness, .y = thickness_minus_top}, {.x = 0.0f, .y = 1.0f});
        place_in_cap(18, {.x = negative_half_thickness, .y = thickness_minus_top}, {.x = -1.0f, .y = 0.0f});
        place(19, {.x = negative_half_thickness, .y = top_minus_thickness}, {.x = -1.0f, .y = 0.0f});
        place_in_cap(20, {.x = negative_half_thickness, .y = top_minus_thickness}, {.x = 0.0f, .y = -1.0f});
        place(21, {.x = left, .y = top_minus_thickness}, {.x = 0.0f, .y = -1.0f});
        place_in_cap(22, {.x = left, .y = top_minus_thickness}, {.x = -1.0f, .y = 0.0f});
        place(23, {.x = left, .y = top}, {.x = -1.0f, .y = 0.0f});
        write_elements(side_first_vertices, 0, {0, 2, 4, 6});
        write_elements(side_first_vertices, 4, {8, 10, 12, 14});
        write_elements(side_first_vertices, 8, {16, 18, 20, 22});
        side_count = 12;
        circle_vertex_count = 24;
        add_cap_triangle(0, 11, 10);
        add_cap_triangle(0, 10, 1);
        add_cap_triangle(1, 10, 3);
        add_cap_triangle(1, 3, 2);
        add_cap_triangle(10, 4, 3);
        add_cap_triangle(10, 9, 4);
        add_cap_triangle(5, 4, 6);
        add_cap_triangle(4, 9, 6);
        add_cap_triangle(9, 7, 6);
        add_cap_triangle(9, 8, 7);
        ASSERT(side_count <= MAX_SIDES);
        break;
    }
    case SupportProfileShape::l_beam: {
        auto const bottom = -(height * 0.5f);
        auto const thickness_minus_right = thickness - right;
        auto const thickness_minus_top = thickness - top;
        auto const left = -right;
        if (chamfered) {
            auto const inset = (parameter > 0.0f) ? parameter : thickness * 0.75f;
            auto const inset_minus_right = inset - right;
            auto const inset_minus_top = inset - top;
            place_in_cap(0, {.x = left, .y = top}, {.x = 0.0f, .y = 1.0f});
            place(1, {.x = thickness_minus_right, .y = top}, {.x = 0.0f, .y = 1.0f});
            place_in_cap(2, {.x = thickness_minus_right, .y = top}, {.x = 1.0f, .y = 0.0f});
            place(3, {.x = thickness_minus_right, .y = thickness_minus_top}, {.x = 1.0f, .y = 0.0f});
            place_in_cap(4, {.x = thickness_minus_right, .y = thickness_minus_top}, {.x = 0.0f, .y = 1.0f});
            place(5, {.x = right, .y = thickness_minus_top}, {.x = 0.0f, .y = 1.0f});
            place_in_cap(6, {.x = right, .y = thickness_minus_top}, {.x = 1.0f, .y = 0.0f});
            place(7, {.x = right, .y = bottom}, {.x = 1.0f, .y = 0.0f});
            place_in_cap(8, {.x = right, .y = bottom}, {.x = 0.0f, .y = -1.0f});
            place_in_cap(9, {.x = inset_minus_right, .y = bottom}, {.x = 0.0f, .y = -1.0f});
            place_in_cap(10, {.x = left, .y = inset_minus_top}, {.x = -1.0f, .y = 0.0f});
            place(11, {.x = left, .y = top}, {.x = -1.0f, .y = 0.0f});
            write_elements(side_first_vertices, 0, {0, 2, 4, 6});
            write_elements(side_first_vertices, 4, {8, 9});
            write_elements(side_first_vertices, 6, {10});
            side_count = 7;
            circle_vertex_count = 12;
            write_elements(triangles, 0, {Triangle{1, 0, 6}, Triangle{1, 6, 2}, Triangle{2, 6, 5}, Triangle{2, 5, 3}, Triangle{3, 5, 4}});
            cap_triangle_count = 5;
            break;
        }
        place_in_cap(0, {.x = left, .y = top}, {.x = 0.0f, .y = 1.0f});
        place(1, {.x = thickness_minus_right, .y = top}, {.x = 0.0f, .y = 1.0f});
        place_in_cap(2, {.x = thickness_minus_right, .y = top}, {.x = 1.0f, .y = 0.0f});
        place(3, {.x = thickness_minus_right, .y = thickness_minus_top}, {.x = 1.0f, .y = 0.0f});
        place_in_cap(4, {.x = thickness_minus_right, .y = thickness_minus_top}, {.x = 0.0f, .y = 1.0f});
        place(5, {.x = right, .y = thickness_minus_top}, {.x = 0.0f, .y = 1.0f});
        place_in_cap(6, {.x = right, .y = thickness_minus_top}, {.x = 1.0f, .y = 0.0f});
        place(7, {.x = right, .y = bottom}, {.x = 1.0f, .y = 0.0f});
        place_in_cap(8, {.x = right, .y = bottom}, {.x = 0.0f, .y = -1.0f});
        place(9, {.x = left, .y = bottom}, {.x = 0.0f, .y = -1.0f});
        place_in_cap(10, {.x = left, .y = bottom}, {.x = -1.0f, .y = 0.0f});
        place(11, {.x = left, .y = top}, {.x = -1.0f, .y = 0.0f});
        write_elements(side_first_vertices, 0, {0, 2, 4, 6});
        write_elements(side_first_vertices, 4, {8, 10});
        side_count = 6;
        circle_vertex_count = 12;
        write_elements(triangles, 0, {Triangle{0, 5, 1}, Triangle{1, 5, 2}, Triangle{2, 5, 4}, Triangle{2, 4, 3}});
        cap_triangle_count = 4;
        break;
    }
    case SupportProfileShape::c_beam: {
        auto const bottom = -(height * 0.5f);
        auto const top_minus_thickness = top - thickness;
        auto const thickness_minus_right = thickness - right;
        auto const thickness_minus_top = thickness - top;
        auto const left = -right;
        if (chamfered) {
            auto const inset = (parameter > 0.0f) ? parameter : thickness * 0.75f;
            auto const inset_minus_right = inset - right;
            auto const inset_minus_top = inset - top;
            auto const top_minus_inset = top - inset;
            place_in_cap(0, {.x = inset_minus_right, .y = top}, {.x = 0.0f, .y = 1.0f});
            place(1, {.x = right, .y = top}, {.x = 0.0f, .y = 1.0f});
            place_in_cap(2, {.x = right, .y = top}, {.x = 1.0f, .y = 0.0f});
            place(3, {.x = right, .y = top_minus_thickness}, {.x = 1.0f, .y = 0.0f});
            place_in_cap(4, {.x = right, .y = top_minus_thickness}, {.x = 0.0f, .y = -1.0f});
            place(5, {.x = thickness_minus_right, .y = top_minus_thickness}, {.x = 0.0f, .y = -1.0f});
            place_in_cap(6, {.x = thickness_minus_right, .y = top_minus_thickness}, {.x = 1.0f, .y = 0.0f});
            place(7, {.x = thickness_minus_right, .y = thickness_minus_top}, {.x = 1.0f, .y = 0.0f});
            place_in_cap(8, {.x = thickness_minus_right, .y = thickness_minus_top}, {.x = 0.0f, .y = 1.0f});
            place(9, {.x = right, .y = thickness_minus_top}, {.x = 0.0f, .y = 1.0f});
            place_in_cap(10, {.x = right, .y = thickness_minus_top}, {.x = 1.0f, .y = 0.0f});
            place(11, {.x = right, .y = bottom}, {.x = 1.0f, .y = 0.0f});
            place_in_cap(12, {.x = right, .y = bottom}, {.x = 0.0f, .y = -1.0f});
            place_in_cap(13, {.x = inset_minus_right, .y = bottom}, {.x = 0.0f, .y = -1.0f});
            place_in_cap(14, {.x = left, .y = inset_minus_top}, {.x = -1.0f, .y = 0.0f});
            place_in_cap(15, {.x = left, .y = top_minus_inset}, {.x = -1.0f, .y = 0.0f});
            place(16, {.x = inset_minus_right, .y = top}, {.x = 0.0f, .y = 1.0f});
            write_elements(side_first_vertices, 0, {0, 2, 4, 6});
            write_elements(side_first_vertices, 4, {8, 10, 12, 13});
            write_elements(side_first_vertices, 8, {14, 15});
            side_count = 10;
            circle_vertex_count = 17;
            write_elements(triangles, 0,
                           {Triangle{1, 0, 3}, Triangle{1, 3, 2}, Triangle{3, 0, 9}, Triangle{3, 9, 8}, Triangle{3, 8, 4}, Triangle{4, 8, 7},
                            Triangle{4, 6, 5}, Triangle{4, 7, 6}});
            cap_triangle_count = 8;
            break;
        }
        place_in_cap(0, {.x = left, .y = top}, {.x = 0.0f, .y = 1.0f});
        place(1, {.x = right, .y = top}, {.x = 0.0f, .y = 1.0f});
        place_in_cap(2, {.x = right, .y = top}, {.x = 1.0f, .y = 0.0f});
        place(3, {.x = right, .y = top_minus_thickness}, {.x = 1.0f, .y = 0.0f});
        place_in_cap(4, {.x = right, .y = top_minus_thickness}, {.x = 0.0f, .y = -1.0f});
        place(5, {.x = thickness_minus_right, .y = top_minus_thickness}, {.x = 0.0f, .y = -1.0f});
        place_in_cap(6, {.x = thickness_minus_right, .y = top_minus_thickness}, {.x = 1.0f, .y = 0.0f});
        place(7, {.x = thickness_minus_right, .y = thickness_minus_top}, {.x = 1.0f, .y = 0.0f});
        place_in_cap(8, {.x = thickness_minus_right, .y = thickness_minus_top}, {.x = 0.0f, .y = 1.0f});
        place(9, {.x = right, .y = thickness_minus_top}, {.x = 0.0f, .y = 1.0f});
        place_in_cap(10, {.x = right, .y = thickness_minus_top}, {.x = 1.0f, .y = 0.0f});
        place(11, {.x = right, .y = bottom}, {.x = 1.0f, .y = 0.0f});
        place_in_cap(12, {.x = right, .y = bottom}, {.x = 0.0f, .y = -1.0f});
        place(13, {.x = left, .y = bottom}, {.x = 0.0f, .y = -1.0f});
        place_in_cap(14, {.x = left, .y = bottom}, {.x = -1.0f, .y = 0.0f});
        place(15, {.x = left, .y = top}, {.x = -1.0f, .y = 0.0f});
        write_elements(side_first_vertices, 0, {0, 2, 4, 6});
        write_elements(side_first_vertices, 4, {8, 10, 12, 14});
        side_count = 8;
        circle_vertex_count = 16;
        write_elements(triangles, 0, {Triangle{1, 0, 3}, Triangle{1, 3, 2}, Triangle{3, 0, 7}, Triangle{3, 7, 4}, Triangle{4, 7, 5}, Triangle{5, 7, 6}});
        cap_triangle_count = 6;
        break;
    }
    case SupportProfileShape::rounded_hollow: {
        auto const half_thickness = thickness * 0.5f;
        auto inset = 0.0f;
        auto angle_numerator = top + top;
        if (chamfered) {
            inset = parameter;
            if (!(inset > 0.0f)) {
                auto const width_limit = static_cast<double>(width) * 0.2;
                auto const height_limit = static_cast<double>(height) * 0.5;
                inset = static_cast<float>((height_limit < width_limit) ? height_limit : width_limit);
            }
            angle_numerator = top * 2.0f - inset;
        }
        auto const angle = std::atan2(angle_numerator, half_thickness - right);
        auto const sine = std::sin(angle);
        auto const cosine = std::cos(angle);
        auto const negative_half_thickness = -half_thickness;
        auto const bottom = -top;
        auto const left = -right;
        if (chamfered) {
            place_in_cap(0, {.x = negative_half_thickness, .y = bottom}, {.x = -sine, .y = cosine});
            place_in_cap(1, {.x = left, .y = top - inset}, {.x = -sine, .y = cosine});
            place_in_cap(2, {.x = inset - right, .y = top}, {.x = 0.0f, .y = 1.0f});
            place_in_cap(3, {.x = right - inset, .y = top}, {.x = 0.0f, .y = 1.0f});
            place_in_cap(4, {.x = right, .y = top - inset}, {.x = sine, .y = cosine});
            place_in_cap(5, {.x = half_thickness, .y = bottom}, {.x = sine, .y = cosine});
            circle_vertex_count = 6;
            write_elements(side_first_vertices, 0, {0});
            write_elements(side_first_vertices, 4, {4});
            write_elements(side_first_vertices, 1, {1, 2});
            write_elements(side_first_vertices, 3, {3});
            finish_fan(5);
            break;
        }
        place_in_cap(0, {.x = negative_half_thickness, .y = bottom}, {.x = -sine, .y = cosine});
        place_in_cap(1, {.x = left, .y = top}, {.x = -sine, .y = cosine});
        place(2, {.x = left, .y = top}, {.x = 0.0f, .y = 1.0f});
        place_in_cap(3, {.x = right, .y = top}, {.x = 0.0f, .y = 1.0f});
        place(4, {.x = right, .y = top}, {.x = sine, .y = cosine});
        place_in_cap(5, {.x = half_thickness, .y = bottom}, {.x = sine, .y = cosine});
        place(6, {.x = half_thickness, .y = bottom}, {.x = 0.0f, .y = -1.0f});
        place(7, {.x = negative_half_thickness, .y = bottom}, {.x = 0.0f, .y = -1.0f});
        circle_vertex_count = 8;
        write_elements(side_first_vertices, 0, {0, 2, 4, 6});
        finish_fan(4);
        break;
    }
    case SupportProfileShape::hollow: {
        auto const bottom = -top;
        auto const left = -right;
        if (chamfered) {
            auto const fraction = 0.06666666f;
            auto const width_inset = width * fraction;
            auto const height_inset = height * fraction;
            auto const smaller_inset = (height_inset < width_inset) ? height_inset : width_inset;
            auto const inset = (parameter > 0.0f) ? parameter : smaller_inset;
            place_in_cap(0, {.x = left, .y = bottom}, {.x = -1.0f, .y = 0.0f});
            place_in_cap(1, {.x = left, .y = top - inset}, {.x = -1.0f, .y = 0.0f});
            place_in_cap(2, {.x = inset - right, .y = top}, {.x = 0.0f, .y = 1.0f});
            place_in_cap(3, {.x = right - inset, .y = top}, {.x = 0.0f, .y = 1.0f});
            place_in_cap(4, {.x = right, .y = top - inset}, {.x = 1.0f, .y = 0.0f});
            place_in_cap(5, {.x = right, .y = bottom}, {.x = 1.0f, .y = 0.0f});
            circle_vertex_count = 6;
            write_elements(side_first_vertices, 0, {0});
            write_elements(side_first_vertices, 4, {4});
            write_elements(side_first_vertices, 1, {1, 2});
            write_elements(side_first_vertices, 3, {3});
            finish_fan(5);
            break;
        }
        place_in_cap(0, {.x = left, .y = bottom}, {.x = -1.0f, .y = 0.0f});
        place_in_cap(1, {.x = left, .y = top}, {.x = -1.0f, .y = 0.0f});
        place(2, {.x = left, .y = top}, {.x = 0.0f, .y = 1.0f});
        place_in_cap(3, {.x = right, .y = top}, {.x = 0.0f, .y = 1.0f});
        place(4, {.x = right, .y = top}, {.x = 1.0f, .y = 0.0f});
        place_in_cap(5, {.x = right, .y = bottom}, {.x = 1.0f, .y = 0.0f});
        place(6, {.x = right, .y = bottom}, {.x = 0.0f, .y = -1.0f});
        place(7, {.x = left, .y = bottom}, {.x = 0.0f, .y = -1.0f});
        circle_vertex_count = 8;
        write_elements(side_first_vertices, 0, {0});
        write_elements(side_first_vertices, 1, {2, 4});
        write_elements(side_first_vertices, 3, {6});
        finish_fan(4);
        break;
    }
    case SupportProfileShape::catwalk_split_in_halves: {
        auto const left = -(width * 0.5f);
        auto const bottom = -(height * 0.5f);
        place_in_cap(0, {.x = left, .y = bottom}, {.x = -1.0f, .y = 0.0f});
        place_in_cap(1, {.x = left, .y = top}, {.x = -1.0f, .y = 0.0f});
        place(2, {.x = left, .y = top}, {.x = 0.0f, .y = 1.0f});
        place(3, {.x = 0.0f, .y = top}, {.x = 0.0f, .y = 1.0f});
        place(4, {.x = right, .y = top}, {.x = 0.0f, .y = 1.0f});
        place_in_cap(5, {.x = right, .y = top}, {.x = 1.0f, .y = 0.0f});
        place_in_cap(6, {.x = right, .y = bottom}, {.x = 1.0f, .y = 0.0f});
        place(7, {.x = right, .y = bottom}, {.x = 0.0f, .y = -1.0f});
        place(8, {.x = 0.0f, .y = bottom}, {.x = 0.0f, .y = -1.0f});
        place(9, {.x = left, .y = bottom}, {.x = 0.0f, .y = -1.0f});
        circle_vertex_count = 10;
        write_elements(side_first_vertices, 0, {0, 2, 3, 5});
        write_elements(side_first_vertices, 4, {7, 8});
        finish_fan(6);
        break;
    }
    case SupportProfileShape::catwalk_split_in_thirds: {
        auto const left = -(width * 0.5f);
        auto const bottom = -(height * 0.5f);
        auto const third = width / 3.0f;
        auto const third_minus_right = third - right;
        auto const right_minus_third = right - third;
        place_in_cap(0, {.x = left, .y = bottom}, {.x = -1.0f, .y = 0.0f});
        place_in_cap(1, {.x = left, .y = top}, {.x = -1.0f, .y = 0.0f});
        place(2, {.x = left, .y = top}, {.x = 0.0f, .y = 1.0f});
        place(3, {.x = third_minus_right, .y = top}, {.x = 0.0f, .y = 1.0f});
        place(4, {.x = right_minus_third, .y = top}, {.x = 0.0f, .y = 1.0f});
        place(5, {.x = right, .y = top}, {.x = 0.0f, .y = 1.0f});
        place_in_cap(6, {.x = right, .y = top}, {.x = 1.0f, .y = 0.0f});
        place_in_cap(7, {.x = right, .y = bottom}, {.x = 1.0f, .y = 0.0f});
        place(8, {.x = right, .y = bottom}, {.x = 0.0f, .y = -1.0f});
        place(9, {.x = right_minus_third, .y = bottom}, {.x = 0.0f, .y = -1.0f});
        place(10, {.x = third_minus_right, .y = bottom}, {.x = 0.0f, .y = -1.0f});
        place(11, {.x = left, .y = bottom}, {.x = 0.0f, .y = -1.0f});
        circle_vertex_count = 12;
        write_elements(side_first_vertices, 0, {0, 2, 3, 4});
        write_elements(side_first_vertices, 4, {6, 8, 9, 10});
        finish_fan(8);
        break;
    }
    default:
        break;
    }
    ASSERT(uses_triangle_fan || circle_vertex_count <= MAX_VERTICES);
    count_and_measure();
}
}
