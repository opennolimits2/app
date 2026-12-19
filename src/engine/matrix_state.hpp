#pragma once

#include "engine/flags.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {
enum class MatrixStateBit : std::uint16_t {
    model_view = 0x1,
    view_projection = 0x2,
    inverse_model_view = 0x4,
    inverse_transposed = 0x8,
    camera_position = 0x10,
    camera_axes = 0x20,
    scene_view_projection = 0x40,
    scene_view = 0x80,
};
}

template <>
inline constexpr bool is_flag_enum<engine::MatrixStateBit> = true;

namespace engine {
struct MainView;
struct ViewState;

struct MatrixState {
    Vector4<float> camera_position;
    Matrix4x4<float> model_view;
    Matrix4x4<float> view_projection;
    Matrix4x4<float> inverse_model_view;
    Matrix4x4<float> inverse_model_view_transposed;
    Vector3<float> right;
    Vector3<float> up;
    MatrixStateBit valid_bits{};
    bool model_view_is_similarity = false;
    bool camera_relative = false;
    bool projection_only = false;
    Matrix4x4<float> model;

    static MatrixState initial();
    static MatrixState& object();
    static MatrixState*& current();
    void set_axes_from_columns(Matrix4x4<float> const& inverse);
    void negate_right_if_camera_relative();
    void update_scene_axes();
    void update_model_view();
};
}
