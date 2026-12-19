#pragma once

#include "engine/base_object.hpp"
#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/oriented_bounding_box.hpp"
#include "engine/bounding_volume.hpp"
#include "engine/flags.hpp"
#include "engine/frustum.hpp"
#include "engine/matrix.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/vector.hpp"
#include "engine/view_pass_key.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/clip_planes.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace engine {

struct SoftwareOcclusionState;

enum class ViewStateFlag : std::uint16_t {
    orthographic = 0x1,
    perspective = 0x2,
    mirrored = 0x4,
    depth_only = 0x8,
    own_clear_color = 0x10,
    similarity = 0x40,
    gui = 0x80,
    without_present = 0x100,
    translated_projection = 0x200,
};
}

template <>
inline constexpr bool is_flag_enum<engine::ViewStateFlag> = true;

namespace engine {
enum class ViewPassType : std::uint8_t {
    main = 0,
    water_reflection = 1,
    water_refraction = 2,
    shadow = 3,
    unset = 4,
};

bool& cube_capture_renders_color();

struct ViewState : BaseObject {
    Vector3<float> camera_position;
    float level_of_detail_distance_bias = 0;
    float level_of_detail_distance_scale = 0;
    Vector3<float> level_of_detail_position;
    Vector3<float> view_direction;
    std::uint32_t render_layer_mask = 0;
    std::uint32_t render_flags = 0;
    std::uint32_t variant_mask = 0;
    std::uint16_t stage_mask = 0;
    ViewPassType pass_type = ViewPassType::main;
    std::uint8_t eye_index = 0;
    ViewStateFlag flags = ViewStateFlag{};
    ViewPassKey pass_key;
    std::int32_t extra_data_slot_index = 0;
    ClipPlanes clip_planes;
    Matrix4x3rm<float> view;
    Matrix4x3rm<float> camera;
    Matrix4x4<float> projection;
    Matrix4x4<float> secondary_projection;
    Frustum frustum;
    std::uint32_t active_plane_mask = 0;
    Vector4<float> tangents;
    Vector4<float> secondary_tangents;
    float aspect_ratio_factor = 0;
    float near = 0;
    float far = 0;
    Vector2<float> sample_offset;
    gui::Rect viewport;
    std::uint32_t clear_color = 0;
    SoftwareOcclusionState* occlusion_state = nullptr;
    std::array<Vector3<float>, 8> local_corners;

    ViewState();
    ViewState(ViewState const& other);
    ViewState* assign(ViewState const& other);
    bool intersects_axis_aligned_box(AxisAlignedBoundingBox const& box, std::uint32_t& plane_mask) const;
    bool intersects_oriented_box(OrientedBoundingBox const& box, std::uint32_t& plane_mask) const;
    void set_perspective(Vector4<float> const& frustum_tangents, Vector4<float> const& secondary_frustum_tangents, float near_distance,
                         float far_distance);
    void set_plane(std::uint32_t index, Plane<float> const& plane);
    void clear_plane(std::uint32_t index);
    bool has_plane(std::uint32_t index) const;
    void translate_projection_xy(Vector2<float> const& offset);
    void update_frustum();
    void set_orthographic(float left, float right, float bottom, float top, float near_distance, float far_distance);
    void set_projection(Matrix4x4<float> const& matrix);
    void set_view(Matrix4x3rm<float> const& matrix, std::uint8_t const& matrix_properties);
    Matrix4x4<float> view_projection() const;
    void up_and_right(Vector3<float>& up, Vector3<float>& right) const;
    bool project(Vector3<float> const& point, Vector3<float>& window) const;
    std::uint32_t render_layers() const;
    std::int32_t extra_data_slot() const;
    float level_of_detail_distance(Vector3<float> const& position) const;
    void store_level_of_detail() const;
    ViewState clipped(bool far_plane_only) const;
    Vector3<float> ray_point_on_view_plane(Vector3<float> const* origin, Vector3<float> const* direction, Vector3<float> const* point) const;

private:
    template <typename ProjectedRadius>
    bool intersects_planes(Vector3<float> const& center, std::uint32_t& plane_mask, ProjectedRadius projected_radius) const;
};

inline std::uint32_t ViewState::render_layers() const {
    return render_layer_mask;
}

inline std::int32_t ViewState::extra_data_slot() const {
    return extra_data_slot_index;
}

}
