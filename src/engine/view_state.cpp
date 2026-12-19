#include "engine/view_state.hpp"

#include "engine/clip_planes.hpp"
#include "engine/engine_initialization.hpp"
#include "engine/game_object.hpp"
#include "engine/intersection.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/program_environment.hpp"
#include "engine/projection.hpp"
#include "engine/render_object.hpp"
#include "engine/shadow_manager.hpp"
#include "engine/view_level_of_detail.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace engine {
namespace {
constexpr auto projection_kind_flags = ViewStateFlag::orthographic | ViewStateFlag::perspective;

constexpr std::uint32_t LAST_PLANE_INDEX = 31;

template <typename Corner>
std::array<Vector3<float>, 8> box_corners(float left, float right, float bottom, float top, Corner near_corner, Corner far_corner) {
    return {
        near_corner(left, bottom), near_corner(right, bottom), near_corner(left, top), near_corner(right, top),
        far_corner(left, bottom),  far_corner(right, bottom),  far_corner(left, top),  far_corner(right, top),
    };
}
}

ViewState::ViewState() {
    camera_position = {};
    level_of_detail_distance_bias = 0;
    level_of_detail_distance_scale = 1;
    level_of_detail_position = {};
    view_direction = {.x = 0, .y = 0, .z = -1};
    render_layer_mask = 0xffffffff;
    render_flags = 0xffffffff;
    variant_mask = 0xffffffff;
    stage_mask = 0xffff;
    pass_type = ViewPassType::unset;
    eye_index = 0;
    flags = ViewStateFlag::similarity;
    pass_key = {};
    extra_data_slot_index = -1;
    view = Matrix4x3rm<float>::identity();
    camera = Matrix4x3rm<float>::identity();
    projection.columns = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};
    secondary_projection.columns = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};
    auto const unit_plane = Plane<float>{.normal = {.x = 1, .y = 0, .z = 0}, .offset = 0};
    for (auto& plane : frustum.planes) {
        plane = unit_plane;
    }
    clip_planes.count = 6;
    for (std::size_t index = 0; index < clip_planes.planes.size(); ++index) {
        clip_planes.planes[index] = index < frustum.planes.size() ? frustum.planes[index] : Plane<float>{};
    }
    active_plane_mask = 0x3f;
    auto const default_tangent = 0.52056706f;
    auto const default_tangents = Vector4<float>{.x = default_tangent, .y = default_tangent, .z = default_tangent, .w = default_tangent};
    tangents = default_tangents;
    secondary_tangents = default_tangents;
    aspect_ratio_factor = 1.0f;
    near = 1;
    far = 2;
    sample_offset = {};
    viewport = {};
    clear_color = 0xff000000;
    occlusion_state = nullptr;
    local_corners = {};
    auto const far_distance = 1000.0f;
    set_frustum_projection(default_tangents, projection, 1.0f, far_distance);
    set_frustum_projection(default_tangents, secondary_projection, 1.0f, far_distance);
    flags = (flags & ~projection_kind_flags) | ViewStateFlag::perspective;
    near = 1;
    far = 1000;
    auto const left = default_tangents.x;
    auto const right = default_tangents.y;
    auto const top = default_tangents.z;
    auto const bottom = default_tangents.w;
    local_corners = {{
        {-left, -bottom, -1},
        {right, -bottom, -1},
        {-left, top, -1},
        {right, top, -1},
        {left * -far_distance, bottom * -far_distance, -far_distance},
        {right * far_distance, bottom * -far_distance, -far_distance},
        {left * -far_distance, top * far_distance, -far_distance},
        {right * far_distance, top * far_distance, -far_distance},
    }};
    update_frustum();
    pass_type = ViewPassType::unset;
    eye_index = 0;
    extra_data_slot_index = -1;
}

ViewState::ViewState(ViewState const& other)
    : camera_position(other.camera_position), level_of_detail_distance_bias(other.level_of_detail_distance_bias),
      level_of_detail_distance_scale(other.level_of_detail_distance_scale), level_of_detail_position(other.level_of_detail_position),
      view_direction(other.view_direction), render_layer_mask(other.render_layer_mask), render_flags(other.render_flags),
      variant_mask(other.variant_mask), stage_mask(other.stage_mask), pass_type(other.pass_type), eye_index(other.eye_index), flags(other.flags), pass_key(other.pass_key),
      extra_data_slot_index(other.extra_data_slot_index), clip_planes(other.clip_planes), view(other.view), camera(other.camera),
      projection(other.projection), secondary_projection(other.secondary_projection), frustum(other.frustum),
      active_plane_mask(other.active_plane_mask), tangents(other.tangents), secondary_tangents(other.secondary_tangents),
      aspect_ratio_factor(other.aspect_ratio_factor), near(other.near), far(other.far), sample_offset(other.sample_offset),
      viewport(other.viewport), clear_color(other.clear_color), occlusion_state(other.occlusion_state), local_corners(other.local_corners) {}

ViewState* ViewState::assign(ViewState const& other) {
    camera_position = other.camera_position;
    level_of_detail_distance_bias = other.level_of_detail_distance_bias;
    level_of_detail_distance_scale = other.level_of_detail_distance_scale;
    level_of_detail_position = other.level_of_detail_position;
    view_direction = other.view_direction;
    render_layer_mask = other.render_layer_mask;
    render_flags = other.render_flags;
    variant_mask = other.variant_mask;
    stage_mask = other.stage_mask;
    pass_type = other.pass_type;
    eye_index = other.eye_index;
    flags = other.flags;
    pass_key = other.pass_key;
    extra_data_slot_index = other.extra_data_slot_index;
    clip_planes = other.clip_planes;
    view = other.view;
    camera = other.camera;
    projection = other.projection;
    secondary_projection = other.secondary_projection;
    frustum = other.frustum;
    active_plane_mask = other.active_plane_mask;
    tangents = other.tangents;
    secondary_tangents = other.secondary_tangents;
    aspect_ratio_factor = other.aspect_ratio_factor;
    near = other.near;
    far = other.far;
    sample_offset = other.sample_offset;
    viewport = other.viewport;
    clear_color = other.clear_color;
    occlusion_state = other.occlusion_state;
    local_corners = other.local_corners;
    return this;
}

template <typename ProjectedRadius>
bool ViewState::intersects_planes(Vector3<float> const& center, std::uint32_t& plane_mask, ProjectedRadius projected_radius) const {
    auto remaining = active_plane_mask & plane_mask;
    std::uint32_t intersecting = 0;
    std::uint32_t plane_bit = 1;
    for (auto const* plane = clip_planes.planes.data(); remaining != 0; ++plane, plane_bit <<= 1) {
        if ((remaining & plane_bit) == 0) {
            continue;
        }
        auto radius = projected_radius(plane->normal);
        auto distance = plane->offset + dot(plane->normal, center);
        if (distance < radius) {
            intersecting |= plane_bit;
        }
        if (distance < -radius) {
            return false;
        }
        remaining ^= plane_bit;
    }
    plane_mask = intersecting;
    return true;
}

bool ViewState::intersects_axis_aligned_box(AxisAlignedBoundingBox const& box, std::uint32_t& plane_mask) const {
    return intersects_planes(box.center, plane_mask, [&](Vector3<float> const& normal) {
        return box.half_extents.x * std::fabs(normal.x) + box.half_extents.y * std::fabs(normal.y) + box.half_extents.z * std::fabs(normal.z);
    });
}

bool ViewState::intersects_oriented_box(OrientedBoundingBox const& box, std::uint32_t& plane_mask) const {
    return intersects_planes(box.center, plane_mask, [&](Vector3<float> const& normal) {
        return box.half_extents.x * std::fabs(dot(normal, box.axes[0])) + box.half_extents.y * std::fabs(dot(normal, box.axes[1])) +
               box.half_extents.z * std::fabs(dot(normal, box.axes[2]));
    });
}

Vector3<float> ViewState::ray_point_on_view_plane(Vector3<float> const* origin, Vector3<float> const* direction, Vector3<float> const* point) const {
    Vector3<float> result = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
    auto const camera_x = camera.rows[0][2];
    auto const camera_y = camera.rows[1][2];
    auto const camera_z = camera.rows[2][2];
    auto length_squared = camera_y * camera_y;
    length_squared = camera_x * camera_x + length_squared;
    length_squared = camera_z * camera_z + length_squared;
    auto const length = std::sqrt(length_squared);
    float normal_x = 0.0f;
    float normal_y = 0.0f;
    float normal_z = 0.0f;
    if (!(length < small_magnitude_bound)) {
        auto const inverse_length = 1.0f / length;
        normal_x = inverse_length * -camera_x;
        normal_y = inverse_length * -camera_y;
        normal_z = inverse_length * -camera_z;
    }
    auto dot = normal_y * point->y;
    dot = normal_x * point->x + dot;
    Plane<float> const plane = {.normal = {.x = normal_x, .y = normal_y, .z = normal_z}, .offset = -normal_z * point->z - dot};
    float distance;
    if (intersect_ray_with_plane(*origin, *direction, plane, result, &distance)) {
        if (distance < 0) {
            result = {.x = origin->x + direction->x, .y = origin->y + direction->y, .z = origin->z + direction->z};
        }
        return result;
    }
    return {.x = origin->x, .y = origin->y, .z = origin->z};
}

void ViewState::set_perspective(Vector4<float> const& frustum_tangents, Vector4<float> const& secondary_frustum_tangents, float near_distance,
                                float far_distance) {
    tangents = frustum_tangents;
    secondary_tangents = secondary_frustum_tangents;
    set_frustum_projection(frustum_tangents, projection, near_distance, far_distance);
    set_frustum_projection(secondary_frustum_tangents, secondary_projection, near_distance, far_distance);
    flags = (flags & ~projection_kind_flags) | ViewStateFlag::perspective;
    near = near_distance;
    far = far_distance;
    auto const scaled_corner = [&](float distance) {
        return [&, distance](float horizontal, float vertical) {
            return Vector3<float>{.x = horizontal * distance, .y = vertical * distance, .z = -distance};
        };
    };
    local_corners = box_corners(-frustum_tangents.x, frustum_tangents.y, -frustum_tangents.w, frustum_tangents.z, scaled_corner(near_distance),
                                scaled_corner(far_distance));
    update_frustum();
}

void ViewState::set_plane(std::uint32_t index, Plane<float> const& plane) {
    if (index > LAST_PLANE_INDEX) {
        return;
    }
    auto const plane_index = static_cast<std::int32_t>(index);
    auto& count = clip_planes.count;
    auto& planes = clip_planes.planes;
    if (count <= plane_index) {
        if (count < plane_index) {
            std::fill(planes.begin() + count, planes.begin() + plane_index, Plane<float>{});
        }
        count = plane_index + 1;
    }
    planes[index] = plane;
    active_plane_mask |= 1u << index;
}

void ViewState::clear_plane(std::uint32_t index) {
    if (index > LAST_PLANE_INDEX) {
        return;
    }
    clip_planes.planes[index] = {};
    if (static_cast<std::int32_t>(index + 1) == clip_planes.count) {
        clip_planes.count = static_cast<std::int32_t>(index);
    }
    active_plane_mask &= ~(1u << index);
}

bool ViewState::has_plane(std::uint32_t index) const {
    if (index > LAST_PLANE_INDEX) {
        return false;
    }
    if (clip_planes.count <= static_cast<std::int32_t>(index)) {
        return false;
    }
    return ((active_plane_mask >> index) & 1) != 0;
}

void ViewState::translate_projection_xy(Vector2<float> const& offset) {
    if (offset.x == 0 && offset.y == 0) {
        return;
    }
    projection.translate_globally_xy(offset);
    secondary_projection.translate_globally_xy(offset);
    flags |= ViewStateFlag::translated_projection;
}

void ViewState::update_frustum() {
    for (std::size_t index = 0; index < local_corners.size(); ++index) {
        transform_point_matrix4x3rm_dispatched(camera, local_corners[index], frustum.corners[index]);
    }
    frustum.compute_planes();
    if (has_flag(flags, ViewStateFlag::mirrored)) {
        for (auto& plane : frustum.planes) {
            plane = {.normal = {.x = -plane.normal.x, .y = -plane.normal.y, .z = -plane.normal.z}, .offset = -plane.offset};
        }
    }
    std::copy(frustum.planes.begin(), frustum.planes.end(), clip_planes.planes.begin());
}

void ViewState::set_orthographic(float left, float right, float bottom, float top, float near_distance, float far_distance) {
    set_orthographic_projection(projection, left, right, bottom, top, near_distance, far_distance);
    flags = (flags & ~projection_kind_flags) | ViewStateFlag::orthographic;
    secondary_projection = projection;
    tangents = {};
    secondary_tangents = {};
    near = near_distance;
    far = far_distance;
    auto const flat_corner = [](float depth) {
        return [depth](float horizontal, float vertical) { return Vector3<float>{.x = horizontal, .y = vertical, .z = depth}; };
    };
    local_corners = box_corners(left, right, bottom, top, flat_corner(-near_distance), flat_corner(-far_distance));
    update_frustum();
}

void ViewState::set_projection(Matrix4x4<float> const& matrix) {
    flags &= ~projection_kind_flags;
    projection = matrix;
    secondary_projection = matrix;
    near = 0;
    far = 0;
    tangents = {};
    secondary_tangents = {};
    auto const near_depth = depth_range_zero_to_one() ? 0.0f : -1.0f;
    auto const clip_corner = [](float depth) {
        return [depth](float horizontal, float vertical) { return Vector3<float>{.x = horizontal, .y = vertical, .z = depth}; };
    };
    auto const clip_corners = box_corners(-1.0f, 1.0f, -1.0f, 1.0f, clip_corner(near_depth), clip_corner(1.0f));
    auto inverse = matrix;
    if (!invert_matrix4x4_dispatched(inverse, inverse)) {
        local_corners = clip_corners;
        update_frustum();
        return;
    }
    for (std::size_t index = 0; index < clip_corners.size(); ++index) {
        auto const& corner = clip_corners[index];
        auto const point = inverse * Vector4<float>{.x = corner.x, .y = corner.y, .z = corner.z, .w = 1};
        local_corners[index] = {.x = point.x / point.w, .y = point.y / point.w, .z = point.z / point.w};
    }
    update_frustum();
}

void ViewState::set_view(Matrix4x3rm<float> const& matrix, std::uint8_t const& matrix_properties) {
    auto const properties = matrix_properties;
    view = matrix;
    auto similarity = ViewStateFlag::similarity;
    if ((properties & 0x2) != 0) {
        camera = matrix;
    } else if ((properties & 0x1) != 0) {
        matrix.invert_similarity_into(camera);
    } else {
        matrix.invert_affine_into(camera);
        similarity = ViewStateFlag{};
    }
    camera_position = {.x = camera.rows[0][3], .y = camera.rows[1][3], .z = camera.rows[2][3]};
    auto const mirrored = (properties & 0x4) != 0 ? ViewStateFlag::mirrored : ViewStateFlag{};
    flags = (flags & ~(ViewStateFlag::mirrored | ViewStateFlag::similarity)) | similarity | mirrored;
    update_frustum();
}

Matrix4x4<float> ViewState::view_projection() const {
    Matrix4x4<float> view_matrix;
    convert_to_matrix4x4(view, view_matrix);
    Matrix4x4<float> result;
    multiply_matrix4x4_dispatched(projection, view_matrix, result);
    return result;
}

void ViewState::up_and_right(Vector3<float>& up, Vector3<float>& right) const {
    up = {.x = camera.rows[0][1], .y = camera.rows[1][1], .z = camera.rows[2][1]};
    auto const axis = Vector3<float>{.x = camera.rows[0][0], .y = camera.rows[1][0], .z = camera.rows[2][0]};
    if (has_flag(flags, ViewStateFlag::mirrored)) {
        right = {.x = -axis.x, .y = -axis.y, .z = -axis.z};
        return;
    }
    right = axis;
}

bool ViewState::project(Vector3<float> const& point, Vector3<float>& window) const {
    Vector3<float> view_point;
    transform_point_matrix4x3rm_dispatched(view, point, view_point);
    auto const clip = projection * Vector4<float>{.x = view_point.x, .y = view_point.y, .z = view_point.z, .w = 1};
    auto const negative_w = -clip.w;
    if (clip.x < negative_w || clip.x > clip.w) {
        return false;
    }
    if (clip.y < negative_w || clip.y > clip.w) {
        return false;
    }
    auto const zero_to_one = depth_range_zero_to_one();
    auto const lowest_depth = zero_to_one ? 0.0f : negative_w;
    if (clip.z < lowest_depth || clip.z > clip.w) {
        return false;
    }
    auto const inverse_w = clip.w != 0 ? 1 / clip.w : 0.0f;
    auto const half_width = static_cast<float>(viewport.width) * 0.5f;
    auto const half_height = static_cast<float>(viewport.height) * 0.5f;
    window.x = clip.x * inverse_w * half_width + half_width + static_cast<float>(viewport.x);
    window.y = inverse_w * clip.y * half_height + half_height + static_cast<float>(viewport.y);
    window.z = inverse_w * clip.z;
    if (zero_to_one) {
        return true;
    }
    window.z = window.z * 0.5f + 0.5f;
    return true;
}

float ViewState::level_of_detail_distance(Vector3<float> const& position) const {
    auto const offset = level_of_detail_position - position;
    auto const squared_distance = offset.x * offset.x + offset.y * offset.y + offset.z * offset.z;
    return squared_distance * level_of_detail_distance_scale + level_of_detail_distance_bias;
}

void ViewState::store_level_of_detail() const {
    ViewLevelOfDetail::current() = {.distance_bias = level_of_detail_distance_bias,
                                      .distance_scale = level_of_detail_distance_scale,
                                      .position = level_of_detail_position,
                                      .view_direction = view_direction};
}

namespace {
constexpr std::array<float, 5> CLIP_NORMAL_X = {-1.0f, 0.0f, 0.0f, 0.0f, 0.0f};

constexpr std::array<float, 5> CLIP_NORMAL_Y = {0.0f, 1.0f, -1.0f, 0.0f, 0.0f};

constexpr std::array<float, 5> CLIP_NORMAL_Z = {0.0f, 0.0f, 0.0f, 1.0f, -1.0f};

constexpr std::uint32_t CLIP_PLANE_SLOT_COUNT = 32;

constexpr std::uint32_t FAR_CLIP_PLANE_SLOT = 5;
}

ViewState ViewState::clipped(bool far_plane_only) const {
    ViewState result(*this);
    auto const distance = clipped_view_distance();
    auto const& position = level_of_detail_position;
    auto const& direction = view_direction;
    if (far_plane_only) {
        auto const scaled_x = distance * direction.x;
        auto const scaled_y = distance * direction.y;
        auto const scaled_z = distance * direction.z;
        auto const point_x = scaled_x + position.x;
        auto const point_y = scaled_y + position.y;
        auto const point_z = scaled_z + position.z;
        Plane<float> const plane = {
            .normal = {-direction.x, -direction.y, -direction.z},
            .offset = -(-direction.x * point_x + -direction.y * point_y + -direction.z * point_z),
        };
        if (distance < result.far) {
            result.set_plane(FAR_CLIP_PLANE_SLOT, plane);
        }
        return result;
    }
    for (std::int32_t index = -1; index != 5; ++index) {
        auto const inside = index >= 0;
        auto const normal_x = inside ? CLIP_NORMAL_X[index] : 1.0f;
        auto const normal_y = inside ? CLIP_NORMAL_Y[index] : 0.0f;
        auto const normal_z = inside ? CLIP_NORMAL_Z[index] : 0.0f;
        auto const scaled_x = distance * normal_x;
        auto const scaled_y = distance * normal_y;
        auto const scaled_z = distance * normal_z;
        auto const point_x = position.x - scaled_x;
        auto const point_y = position.y - scaled_y;
        auto const point_z = position.z - scaled_z;
        Plane<float> const plane = {
            .normal = {normal_x, normal_y, normal_z},
            .offset = -(normal_x * point_x + normal_y * point_y + normal_z * point_z),
        };
        for (std::uint32_t slot = 0; slot != CLIP_PLANE_SLOT_COUNT; ++slot) {
            if (!result.has_plane(slot)) {
                result.set_plane(slot, plane);
                break;
            }
        }
    }
    return result;
}
}
