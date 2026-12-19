#include "nolimits/edit_object_matrix_stack.hpp"

#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style_car_edit_objects.hpp"
#include "nolimits/coaster_styles.hpp"
#include "nolimits/edit_object.hpp"
#include "nolimits/park.hpp"
#include "nolimits/ride.hpp"
#include "nolimits/support_template.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
void EditObjectMatrixStack::add_zero_car_outline(std::array<engine::Vector3<float>, 9> const& outline) {
    add_spatial_line(&outline[0], &outline[1]);
    add_spatial_line(&outline[1], &outline[2]);
    add_spatial_line(&outline[2], &outline[3]);
    add_spatial_line(&outline[3], &outline[8]);
    add_spatial_line(&outline[8], &outline[0]);
    add_spatial_line(&outline[4], &outline[5]);
    add_spatial_line(&outline[5], &outline[6]);
    add_spatial_line(&outline[6], &outline[7]);
    add_spatial_line(&outline[7], &outline[8]);
    add_spatial_line(&outline[8], &outline[4]);
    add_spatial_line(&outline[0], &outline[4]);
    add_spatial_line(&outline[1], &outline[5]);
    add_spatial_line(&outline[2], &outline[6]);
    add_spatial_line(&outline[3], &outline[7]);
}

void EditObjectMatrixStack::add_corner_loop(std::array<engine::Vector3<float>, 4> const& corners) {
    add_spatial_line(&corners[0], &corners[1]);
    add_spatial_line(&corners[1], &corners[2]);
    add_spatial_line(&corners[2], &corners[3]);
    add_spatial_line(&corners[3], &corners[0]);
}

void EditObjectMatrixStack::add_triangle_loop(std::array<engine::Vector3<float>, 3> const& corners) {
    add_spatial_line(&corners[0], &corners[1]);
    add_spatial_line(&corners[1], &corners[2]);
    add_spatial_line(&corners[2], &corners[0]);
}

EditObjectMatrixStack::EditObjectMatrixStack(EditObject* object) : edit_object(object) {
    matrices.reserve(4);
}

void EditObjectMatrixStack::push(engine::Matrix4x3rm<float> const& matrix) {
    if (matrices.empty()) {
        matrices.push_back(matrix);
        return;
    }
    auto const combined = matrices.back() * matrix;
    matrices.push_back(combined);
}

void EditObjectMatrixStack::push_converted(engine::Matrix4x3rm<double> const& matrix) {
    engine::Matrix4x3rm<float> converted;
    engine::convert(matrix, converted);
    push(converted);
}

void EditObjectMatrixStack::pop() {
    if (!matrices.empty()) {
        matrices.pop_back();
    }
}

void EditObjectMatrixStack::set_color(std::uint32_t new_color) {
    edit_object->set_color(new_color);
}

void EditObjectMatrixStack::add_line(engine::Vector2<float> const* from, engine::Vector2<float> const* to) {
    if (matrices.empty()) {
        engine::Vector3<float> const first = {.x = from->x, .y = from->y, .z = 0.0f};
        engine::Vector3<float> const second = {.x = to->x, .y = to->y, .z = 0.0f};
        edit_object->add_line(&first, &second);
        return;
    }
    auto const& top = matrices.back();
    auto const first = top.transform_point_xy(*from);
    auto const second = top.transform_point_xy(*to);
    edit_object->add_line(&first, &second);
}

void EditObjectMatrixStack::append_matrix(engine::Matrix4x3rm<float> const& matrix) {
    matrices.push_back(matrix);
}

void EditObjectMatrixStack::append_converted_matrix(engine::Matrix4x3rm<double> const& matrix) {
    engine::convert(matrix, matrices.emplace_back());
}

void EditObjectMatrixStack::add_spatial_line(engine::Vector3<float> const* from, engine::Vector3<float> const* to) {
    auto* const target = edit_object;
    if (matrices.empty()) {
        target->add_line(from, to);
        return;
    }
    auto const& top = matrices.back();
    engine::Vector3<float> first;
    engine::transform_point_matrix4x3rm_dispatched(top, *from, first);
    engine::Vector3<float> second;
    engine::transform_point_matrix4x3rm_dispatched(top, *to, second);
    target->add_line(&first, &second);
}

void EditObjectMatrixStack::add_box_lines(engine::Vector3<float> const* corners) {
    add_spatial_line(&corners[0], &corners[1]);
    add_spatial_line(&corners[1], &corners[2]);
    add_spatial_line(&corners[2], &corners[3]);
    add_spatial_line(&corners[3], &corners[0]);
    add_spatial_line(&corners[4], &corners[5]);
    add_spatial_line(&corners[5], &corners[6]);
    add_spatial_line(&corners[6], &corners[7]);
    add_spatial_line(&corners[7], &corners[4]);
    add_spatial_line(&corners[0], &corners[4]);
    add_spatial_line(&corners[1], &corners[5]);
    add_spatial_line(&corners[2], &corners[6]);
    add_spatial_line(&corners[3], &corners[7]);
}
}
