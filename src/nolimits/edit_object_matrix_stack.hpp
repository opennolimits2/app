#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/edit_object.hpp"
#include "nolimits/edit_object_draw_object.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace nolimits {
struct EditObjectMatrixStack {
    EditObject* edit_object;
    std::vector<engine::Matrix4x3rm<float>> matrices;

    explicit EditObjectMatrixStack(EditObject* object);
    EditObjectMatrixStack(EditObjectMatrixStack const&) = delete;
    EditObjectMatrixStack& operator=(EditObjectMatrixStack const&) = delete;

    void append_matrix(engine::Matrix4x3rm<float> const& matrix);
    void push(engine::Matrix4x3rm<float> const& matrix);
    void push_converted(engine::Matrix4x3rm<double> const& matrix);
    void append_converted_matrix(engine::Matrix4x3rm<double> const& matrix);
    void pop();
    void set_color(std::uint32_t new_color);
    void add_line(engine::Vector2<float> const* from, engine::Vector2<float> const* to);
    void add_spatial_line(engine::Vector3<float> const* from, engine::Vector3<float> const* to);
    void add_box_lines(engine::Vector3<float> const* corners);
    void add_corner_loop(std::array<engine::Vector3<float>, 4> const& corners);
    void add_triangle_loop(std::array<engine::Vector3<float>, 3> const& corners);
    void add_zero_car_outline(std::array<engine::Vector3<float>, 9> const& outline);
};
}
