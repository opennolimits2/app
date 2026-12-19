#include "nolimits/cap_template.hpp"

#include "engine/allege.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "engine/value_noise.hpp"
#include "engine/vector.hpp"
#include "nolimits/creation_mesh.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/creation_vertex.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace nolimits {

namespace {
using Matrix = engine::Matrix4x3rm<float>;
using Vector3 = engine::Vector3<float>;

constexpr float TWO_PI = 6.2831855f;
constexpr float MINIMUM_LENGTH = 0x1p-22f;

float plane_height(Vector3 const& plane_normal, float x, float y) {
    auto const y_product = plane_normal.y * y;
    return (-plane_normal.x * x - y_product) / plane_normal.z;
}

Matrix transposed_rotation(Matrix const& frame) {
    auto const& rows = frame.rows;
    return {.rows = {{{rows[0][0], rows[1][0], rows[2][0], 0}, {rows[0][1], rows[1][1], rows[2][1], 0}, {rows[0][2], rows[1][2], rows[2][2], 0}}}};
}

struct BoxSection {
    std::array<engine::Vector2<float>, 12> corners = {};
    std::array<engine::Vector2<float>, 8> normals = {};
    std::array<std::int32_t, 12> normal_indices = {};
    std::array<std::int32_t, 12> corner_indices = {};
    std::array<std::array<std::int32_t, 2>, 12> sides = {};
    std::int32_t corner_count = 0;
    std::int32_t vertex_count = 0;
    std::int32_t normal_count = 0;
};

constexpr float DIAGONAL = 0.70710677f;

BoxSection box_section(BoxBeamOption options, float width, float height) {
    auto const half_height = height * 0.5f;
    auto const half_width = width * 0.5f;
    auto const chamfer = (height < width ? height : width) * 0.1f;
    BoxSection section;
    if (has_flag(options, BoxBeamOption::octagonal)) {
        auto const inset = chamfer * -DIAGONAL + chamfer;
        section.corners = {{{-half_width, half_height - chamfer},
                            {inset - half_width, half_height - inset},
                            {chamfer - half_width, half_height},
                            {half_width - chamfer, half_height},
                            {half_width - inset, half_height - inset},
                            {half_width, half_height - chamfer},
                            {half_width, chamfer - half_height},
                            {half_width - inset, inset - half_height},
                            {half_width - chamfer, -half_height},
                            {chamfer - half_width, -half_height},
                            {inset - half_width, inset - half_height},
                            {-half_width, chamfer - half_height}}};
        section.normals = {{{-1, 0}, {-DIAGONAL, DIAGONAL}, {0, 1}, {DIAGONAL, DIAGONAL}, {1, 0}, {DIAGONAL, -DIAGONAL}, {0, -1}, {-DIAGONAL, -DIAGONAL}}};
        section.normal_indices = {0, 1, 2, 2, 3, 4, 4, 5, 6, 6, 7, 0};
        section.corner_indices = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
        section.sides = {{{0, 1}, {1, 2}, {2, 3}, {3, 4}, {4, 5}, {5, 6}, {6, 7}, {7, 8}, {8, 9}, {9, 10}, {10, 11}, {11, 0}}};
        section.corner_count = 12;
        section.vertex_count = 12;
        section.normal_count = 8;
        return section;
    }
    section.normals = {{{-1, 0}, {0, 1}, {1, 0}, {0, -1}}};
    section.normal_count = 4;
    if (has_flag(options, BoxBeamOption::chamfered)) {
        section.corners = {{{-half_width, half_height - chamfer},
                            {chamfer - half_width, half_height},
                            {half_width - chamfer, half_height},
                            {half_width, half_height - chamfer},
                            {half_width, chamfer - half_height},
                            {half_width - chamfer, -half_height},
                            {chamfer - half_width, -half_height},
                            {-half_width, chamfer - half_height}}};
        section.normal_indices = {0, 1, 1, 2, 2, 3, 3, 0};
        section.corner_indices = {0, 1, 2, 3, 4, 5, 6, 7};
        section.sides = {{{0, 1}, {1, 2}, {2, 3}, {3, 4}, {4, 5}, {5, 6}, {6, 7}, {7, 0}}};
        section.corner_count = 8;
        section.vertex_count = 8;
        return section;
    }
    section.corners = {{{-half_width, half_height}, {half_width, half_height}, {half_width, -half_height}, {-half_width, -half_height}}};
    section.normal_indices = {1, 1, 2, 2, 3, 3, 0, 0};
    section.corner_indices = {0, 1, 1, 2, 2, 3, 3, 0};
    section.sides = {{{0, 1}, {2, 3}, {4, 5}, {6, 7}}};
    section.corner_count = 4;
    section.vertex_count = 8;
    return section;
}

}

struct BoxTexture {
    float offset_u = 0;
    float offset_v = 0;
    bool mirrored = false;
};

namespace {

bool plane_of_up_vector(Matrix const& frame, Vector3 const& from, Vector3 const& to, Vector3 const& up, Vector3& plane_normal) {
    auto const direction = to - from;
    auto const direction_length = engine::length(direction);
    if (!(direction_length >= MINIMUM_LENGTH)) {
        return false;
    }
    auto const up_length = engine::length(up);
    if (!(up_length >= MINIMUM_LENGTH)) {
        return false;
    }
    auto const direction_unit = direction * (1.0f / direction_length);
    auto const up_unit = up * (1.0f / up_length);
    if (!(std::fabs(engine::dot(direction_unit, up_unit)) >= 0.16f)) {
        return false;
    }
    plane_normal = transposed_rotation(frame).rotate_vector(up);
    return true;
}
}

void CreationMeshBuilder::add_box_vertex(engine::Matrix3x3<float> const& basis, BoxTexture const& texture, Vector3 const& position) {
    auto const mapped = basis * (position * 0.7692308f);
    auto const texture_u = texture.offset_u + mapped.x;
    auto const texture_v = texture.offset_v + mapped.y;
    texture_coordinate = {.x = texture.mirrored ? -texture_u : texture_u, .y = texture_v};
    add_vertex(position);
}

void frame_between_points(Vector3 const& from, Vector3 const& to, Matrix& frame, Vector3* center, float* distance, float roll) {
    auto const delta_x = to.x - from.x;
    auto const delta_y = to.y - from.y;
    auto const delta_z = to.z - from.z;
    auto const pitch = std::atan2(delta_y, std::sqrt(delta_x * delta_x + delta_z * delta_z));
    auto const yaw = std::atan2(-delta_x, -delta_z);
    if (distance != nullptr) {
        *distance = std::sqrt(delta_x * delta_x + delta_y * delta_y + delta_z * delta_z);
    }
    if (center != nullptr) {
        auto const half_x = delta_x * 0.5f;
        auto const half_y = delta_y * 0.5f;
        auto const half_z = delta_z * 0.5f;
        center->x = half_x + from.x;
        center->y = half_y + from.y;
        center->z = half_z + from.z;
    }
    frame.set_rotation_around_y(yaw);
    frame.rotate_locally_around_x(pitch);
    if (roll != 0) {
        frame.rotate_locally_around_z(roll);
    }
    frame.rows[0][3] = from.x;
    frame.rows[1][3] = from.y;
    frame.rows[2][3] = from.z;
}

void CreationMeshBuilder::add_circle(float radius, Matrix const& frame, std::int32_t segments, CircleSetup const& setup) {
    auto const flags = setup.flags;
    auto uses_plane = false;
    auto lowered_by_second_plane = false;
    auto raised_by_second_plane = false;
    if ((flags & circle_flag::CUT_BY_PLANE) != 0 && std::fabs(setup.first_plane_normal.z) >= MINIMUM_LENGTH) {
        auto const second_plane_valid = std::fabs(setup.second_plane_normal.z) >= MINIMUM_LENGTH;
        lowered_by_second_plane = second_plane_valid && (flags & circle_flag::LOWERED_BY_SECOND_PLANE) != 0;
        raised_by_second_plane = second_plane_valid && (flags & circle_flag::RAISED_BY_SECOND_PLANE) != 0;
        uses_plane = true;
    }
    auto const previous_tangent_space = has_tangent_space;
    has_tangent_space = true;
    std::array<CreationVertex, 3> ring;
    for (auto& slot : ring) {
        slot.vertex.color = color;
    }
    auto const arc = (flags & circle_flag::ARC) == 0 ? TWO_PI : setup.end_angle - setup.start_angle;
    auto const sweep = arc > 0 ? std::fmin(arc, TWO_PI) : 0.0f;
    auto const texture_whole = (flags & circle_flag::CLOSED) != 0 ? std::floor(setup.texture_offset.x) : 0.0f;
    auto const vertex_total = segments + static_cast<std::int32_t>((flags & circle_flag::CLOSED) >> 5);
    if (vertex_total < 1) {
        has_tangent_space = previous_tangent_space;
        return;
    }
    auto const texture_start = setup.texture_offset.x - texture_whole;
    auto const segment_count = static_cast<float>(segments);
    auto const tangent_sign = (flags & circle_flag::MIRRORED_TEXTURE) == 0 ? 1.0f : -1.0f;
    for (std::int32_t index = 0; index != vertex_total; ++index) {
        auto& slot = ring[static_cast<std::size_t>(index) % 3];
        auto const step = (flags & circle_flag::REVERSED_ORDER) == 0 ? index : vertex_total - 1 - index;
        auto const fraction = static_cast<float>(step) / segment_count;
        auto const angle = sweep * fraction + setup.start_angle;
        auto const sine = static_cast<float>(std::sin(static_cast<double>(angle)));
        auto const cosine = static_cast<float>(std::cos(static_cast<double>(angle)));
        if ((flags & circle_flag::TRIANGLES) == 0) {
            auto normal = frame.rotate_vector({.x = sine, .y = cosine, .z = 0});
            if ((flags & circle_flag::INVERTED_NORMALS) != 0) {
                normal = engine::negated(normal);
            }
            slot.vertex.normal = normal;
            Vector3 tangent_direction = {.x = cosine, .y = -sine, .z = 0};
            if ((flags & circle_flag::REVERSED_WINDING) != 0) {
                tangent_direction = {.x = -cosine, .y = sine, .z = -0.0f};
            }
            slot.tangent = frame.rotate_vector(tangent_direction);
            engine::cross_dispatched(slot.vertex.normal, slot.tangent, slot.binormal);
        }
        auto const scaled_x = sine * radius;
        auto const scaled_y = cosine * radius;
        auto height = 0.0f;
        if (uses_plane) {
            height = plane_height(setup.first_plane_normal, scaled_x, scaled_y);
            if (lowered_by_second_plane) {
                auto const second_height = plane_height(setup.second_plane_normal, scaled_x, scaled_y);
                if (second_height < height) {
                    height = second_height;
                }
            } else if (raised_by_second_plane) {
                auto const second_height = plane_height(setup.second_plane_normal, scaled_x, scaled_y);
                if (!(second_height <= height)) {
                    height = second_height;
                }
            }
        }
        Vector3 const local = {.x = scaled_x + setup.center_offset.x, .y = scaled_y + setup.center_offset.y, .z = height};
        engine::transform_point_matrix4x3rm_dispatched(frame, local, slot.vertex.position);
        auto texture_u = 0.0f;
        auto texture_v = 0.0f;
        if ((flags & circle_flag::PLANAR_TEXTURE_MAPPING) != 0) {
            auto mapped_x = 0.0f;
            if (uses_plane) {
                auto const plane_angle = std::atan2(setup.first_plane_normal.x, setup.first_plane_normal.y);
                auto const plane_sine = std::sin(plane_angle);
                auto const plane_cosine = std::cos(plane_angle);
                auto const projected_x = plane_sine * height + local.x;
                auto const projected_y = plane_cosine * height + local.y;
                mapped_x = projected_x * setup.texture_scale.x + setup.texture_offset.x;
                texture_v = projected_y * setup.texture_scale.y + setup.texture_offset.y;
            } else {
                mapped_x = local.x * setup.texture_scale.x + setup.texture_offset.x;
                texture_v = local.y * setup.texture_scale.y + setup.texture_offset.y;
            }
            texture_u = (flags & circle_flag::MIRRORED_TEXTURE) == 0 ? mapped_x : -mapped_x;
        } else if ((flags & circle_flag::POLAR_TEXTURE_MAPPING) != 0) {
            auto const polar_u = sine * 0.5f + 0.5f;
            texture_v = cosine * 0.5f + 0.5f;
            texture_u = (flags & circle_flag::MIRRORED_TEXTURE) == 0 ? polar_u : 1.0f - polar_u;
        } else {
            auto const along = (flags & circle_flag::REVERSED_WINDING) == 0 ? fraction : 1.0f - fraction;
            texture_u = along * setup.texture_scale.x + texture_start;
            texture_v = setup.texture_offset.y;
            if (height != 0 && setup.texture_height_scale != 0) {
                texture_v = height * setup.texture_height_scale + setup.texture_offset.y;
            }
        }
        if ((flags & circle_flag::SWAPPED_TEXTURE_AXES) != 0) {
            std::swap(texture_u, texture_v);
        }
        slot.vertex.texture_coordinates[0] = {.x = texture_u, .y = texture_v};
        if ((flags & circle_flag::TRIANGLES) == 0) {
            emit_vertex(slot);
            continue;
        }
        if (index == 2) {
            auto& first_slot = ring[0];
            engine::triangle_normal(ring[0].vertex.position, ring[1].vertex.position, ring[2].vertex.position, first_slot.vertex.normal);
            if ((flags & circle_flag::INVERTED_NORMALS) != 0) {
                first_slot.vertex.normal = engine::negated(first_slot.vertex.normal);
            }
            if ((flags & circle_flag::POLAR_TEXTURE_MAPPING) != 0) {
                first_slot.tangent = frame.rotate_vector({.x = tangent_sign, .y = 0, .z = 0});
            } else {
                auto const edge = ring[1].vertex.position - ring[0].vertex.position;
                auto const edge_length = engine::length(edge);
                first_slot.tangent = {};
                if (!(edge_length < MINIMUM_LENGTH)) {
                    first_slot.tangent = edge * (1.0f / edge_length);
                }
            }
            engine::cross_dispatched(first_slot.vertex.normal, first_slot.tangent, first_slot.binormal);
            ring[1].copy_tangent_space(first_slot);
            ring[2].copy_tangent_space(first_slot);
            emit_vertex(ring[0]);
            emit_vertex(ring[1]);
            emit_vertex(ring[2]);
            continue;
        }
        if (index >= 3) {
            emit_vertex(slot);
        }
    }
    has_tangent_space = previous_tangent_space;
}

void CreationMeshBuilder::add_tube(engine::RefObject* material, std::int32_t segments, std::uint32_t const& options, Vector3 const& from,
                                   Vector3 const& to, float radius, bool has_start_up, Vector3 const& start_up, bool has_end_up,
                                   Vector3 const& end_up) {
    auto const option_bits = options;
    Matrix start_frame;
    auto distance = 0.0f;
    frame_between_points(from, to, start_frame, nullptr, &distance, 0);
    auto end_frame = start_frame;
    end_frame.rows[0][3] = to.x;
    end_frame.rows[1][3] = to.y;
    end_frame.rows[2][3] = to.z;
    auto const first_random = engine::random_fraction();
    auto const second_random = engine::random_fraction();
    auto const circumference = radius * TWO_PI;
    Vector3 start_plane = {.x = 0, .y = 0, .z = 1};
    std::uint32_t start_flags = 0;
    if (has_start_up && plane_of_up_vector(start_frame, from, to, start_up, start_plane)) {
        start_flags = circle_flag::CUT_BY_PLANE;
    }
    auto const closed = option_bits & tube_option::CLOSED;
    auto const second_random_offset = static_cast<float>(second_random);
    auto const texture_length = distance / circumference;
    Vector3 end_plane = {.x = 0, .y = 0, .z = 1};
    std::uint32_t end_flags = 0;
    if (has_end_up && plane_of_up_vector(end_frame, from, to, end_up, end_plane)) {
        end_flags = circle_flag::CUT_BY_PLANE;
    }
    auto const first_random_offset = static_cast<float>(first_random);
    auto const end_texture_offset = texture_length + second_random_offset;
    auto const ring_flags = closed << 5;
    auto const segment_count = segments > 3 ? segments : 3;
    default_material = engine::IntrusivePointer<engine::RefObject>::retained(material);
    auto const first_vertex = vertex_count();
    Vector3 const axis = {.x = 0, .y = 0, .z = 1};
    engine::Vector2<float> const unit_scale = {.x = 1, .y = 1};
    CircleSetup const start_ring = {.flags = start_flags | ring_flags,
                                    .first_plane_normal = start_plane,
                                    .second_plane_normal = axis,
                                    .texture_offset = {.x = first_random_offset, .y = second_random_offset},
                                    .texture_scale = unit_scale};
    add_circle(radius, start_frame, segment_count, start_ring);
    CircleSetup const end_ring = {.flags = end_flags | ring_flags,
                                  .first_plane_normal = end_plane,
                                  .second_plane_normal = axis,
                                  .texture_offset = {.x = first_random_offset, .y = end_texture_offset},
                                  .texture_scale = unit_scale};
    add_circle(radius, end_frame, segment_count, end_ring);
    if (closed == 0) {
        for (std::int32_t index = 0; index != segment_count; ++index) {
            auto const next = index == segment_count - 1 ? 0 : index + 1;
            auto const next_vertex = next + first_vertex;
            auto const opposite = segment_count + first_vertex + index;
            add_face(next_vertex, next_vertex + segment_count, opposite, nullptr);
            add_face(opposite, first_vertex + index, next_vertex, nullptr);
        }
    } else {
        for (std::int32_t index = 0; index != segment_count; ++index) {
            auto const ring_start = segment_count + first_vertex;
            auto const current = first_vertex + index;
            auto const opposite = index + 1 + ring_start;
            auto const next = current + 1;
            add_face(next, ring_start + index + 2, opposite, nullptr);
            add_face(opposite, current, next, nullptr);
        }
    }
    if ((option_bits & tube_option::START_CAP) != 0) {
        auto const cap_first = vertex_count();
        CircleSetup const cap = {.flags = start_flags | circle_flag::PLANAR_TEXTURE_MAPPING | circle_flag::INVERTED_NORMALS | circle_flag::TRIANGLES,
                                 .first_plane_normal = start_plane,
                                 .second_plane_normal = axis,
                                 .texture_offset = {.x = first_random_offset, .y = second_random_offset},
                                 .texture_scale = unit_scale};
        add_circle(radius, start_frame, segment_count, cap);
        for (std::int32_t index = 0; index != segment_count - 2; ++index) {
            add_face(cap_first + index + 2, cap_first + index + 1, cap_first, nullptr);
        }
    }
    if ((option_bits & tube_option::END_CAP) != 0) {
        auto const cap_first = vertex_count();
        CircleSetup const cap = {.flags = end_flags | circle_flag::PLANAR_TEXTURE_MAPPING | circle_flag::TRIANGLES,
                                 .first_plane_normal = end_plane,
                                 .second_plane_normal = axis,
                                 .texture_offset = {.x = first_random_offset, .y = end_texture_offset},
                                 .texture_scale = unit_scale};
        add_circle(radius, end_frame, segment_count, cap);
        for (std::int32_t index = 0; index != segment_count - 2; ++index) {
            add_face(cap_first, cap_first + index + 1, cap_first + index + 2, nullptr);
        }
    }
    default_material.reset();
}

void CreationMeshBuilder::add_slab(engine::RefObject* material, Vector3 const& first, Vector3 const& second, Vector3 const& third,
                                   Vector3 const& fourth, float thickness) {
    Vector3 normal;
    engine::quad_normal(first, second, third, fourth, normal);
    auto const upper_offset = thickness * 0.5f;
    auto const lower_offset = thickness * -0.5f;
    std::array<Vector3, 8> const corners = {
        first + normal * upper_offset, second + normal * upper_offset, third + normal * upper_offset, fourth + normal * upper_offset,
        first + normal * lower_offset, second + normal * lower_offset, third + normal * lower_offset, fourth + normal * lower_offset,
    };
    default_material = engine::IntrusivePointer<engine::RefObject>::retained(material);
    add_flat_quad(corners[0], corners[1], corners[2], corners[3], nullptr);
    add_flat_quad(corners[4], corners[7], corners[6], corners[5], nullptr);
    add_flat_quad(corners[5], corners[1], corners[0], corners[4], nullptr);
    add_flat_quad(corners[3], corners[7], corners[6], corners[2], nullptr);
    add_flat_quad(corners[0], corners[3], corners[7], corners[4], nullptr);
    add_flat_quad(corners[1], corners[5], corners[6], corners[2], nullptr);
    default_material.reset();
}

void CapTemplate::add_ring(CreationMeshBuilder* builder, ProfileRingSetup const& setup, Matrix const& frame) const {
    if (side_count == 0 || circle_vertex_count == 0) {
        return;
    }
    auto const flags = setup.flags;
    auto const& plane = setup.plane_normal;
    auto const cuts = std::fabs(plane.z) >= MINIMUM_LENGTH && (flags & profile_ring_flag::CUT_BY_PLANE) != 0;
    auto const previous_tangent_space = builder->has_tangent_space;
    builder->has_tangent_space = true;
    auto const caps = (flags & profile_ring_flag::CAP) != 0;
    if (caps && cap_vertex_count == 0) {
        return;
    }
    auto texture_frame = Matrix::identity();
    Vector3 cap_tangent = {.x = 1, .y = 0, .z = 0};
    if (caps && cuts) {
        auto const squared_x = plane.x * plane.x;
        auto const squared_z = plane.z * plane.z;
        auto const pitch = std::atan2(plane.y, std::sqrt(squared_x + squared_z));
        auto const yaw = std::atan2(-plane.x, -plane.z);
        texture_frame.set_rotation_around_y(yaw);
        texture_frame.rotate_locally_around_x(pitch);
        cap_tangent = texture_frame.rotate_vector({.x = 1, .y = 0, .z = 0});
        texture_frame.transpose_rotation();
    }
    texture_frame.scale_globally(setup.texture_scale.x, setup.texture_scale.y, 1.0f);
    texture_frame.rows[0][3] = setup.texture_offset.x + texture_frame.rows[0][3];
    texture_frame.rows[1][3] = setup.texture_offset.y + texture_frame.rows[1][3];
    texture_frame.rows[2][3] = texture_frame.rows[2][3] + 0.0f;
    std::array<Vector3, 24> locals;
    std::array<engine::Vector2<float>, 24> texture_coordinates;
    auto const count = circle_vertex_count;
    auto travelled = 0.0;
    for (std::int32_t index = 0; index < count; ++index) {
        auto const slot = static_cast<std::size_t>(index);
        auto const& corner = points[slot].position;
        auto fraction = 0.0f;
        if (index == count - 1 && index != 0) {
            fraction = perimeter >= static_cast<double>(MINIMUM_LENGTH) ? 1.0f : 0.0f;
        } else if (index != 0) {
            auto const& previous = points[slot - 1].position;
            auto const delta_x = corner.x - previous.x;
            auto const delta_y = corner.y - previous.y;
            travelled = travelled + static_cast<double>(std::sqrt(delta_x * delta_x + delta_y * delta_y));
            auto const ratio = travelled / perimeter;
            fraction = static_cast<float>(!(perimeter >= static_cast<double>(MINIMUM_LENGTH)) ? 0.0 : ratio);
        }
        auto const height = cuts ? plane_height(plane, corner.x, corner.y) : 0.0f;
        locals[slot] = {.x = corner.x, .y = corner.y, .z = height};
        auto texture_u = 0.0f;
        auto texture_v = 0.0f;
        if (caps) {
            Vector3 mapped;
            engine::transform_point_matrix4x3rm_dispatched(texture_frame, locals[slot], mapped);
            texture_u = mapped.x;
            texture_v = mapped.y;
        } else {
            texture_u = fraction * setup.texture_scale.x + setup.texture_offset.x;
            texture_v = setup.texture_offset.y;
            if (height != 0 && setup.texture_height_scale != 0) {
                texture_v = height * setup.texture_height_scale + setup.texture_offset.y;
            }
        }
        if ((flags & profile_ring_flag::SWAPPED_TEXTURE_AXES) != 0) {
            std::swap(texture_u, texture_v);
        }
        texture_coordinates[slot] = {.x = texture_u, .y = texture_v};
    }
    for (std::int32_t index = 0; index < count; ++index) {
        auto const slot = static_cast<std::size_t>(index);
        auto const& point = points[slot];
        if (caps && !point.in_cap) {
            continue;
        }
        Vector3 position;
        engine::transform_point_matrix4x3rm_dispatched(frame, locals[slot], position);
        if ((flags & profile_ring_flag::PLANAR_HEIGHT) != 0) {
            position.y = frame.transform_planar_point(point.position).y;
        }
        Vector3 vertex_normal;
        Vector3 tangent_vector;
        Vector3 binormal_vector;
        if (caps) {
            Vector3 direction = {.x = 0, .y = 0, .z = -1};
            if (cuts) {
                direction = !(engine::dot(direction, plane) < 0) ? plane : engine::negated(plane);
            }
            vertex_normal = engine::normalized(frame.rotate_vector(direction));
            tangent_vector = engine::normalized(frame.rotate_vector(cuts ? cap_tangent : Vector3{.x = 1, .y = 0, .z = 0}));
            if ((flags & profile_ring_flag::INVERTED_NORMALS) != 0) {
                vertex_normal = engine::negated(vertex_normal);
            }
            engine::cross_dispatched(vertex_normal, tangent_vector, binormal_vector);
        } else {
            vertex_normal = engine::normalized(frame.rotate_vector({.x = point.normal.x, .y = point.normal.y, .z = 0}));
            if ((flags & profile_ring_flag::INVERTED_NORMALS) != 0) {
                vertex_normal = engine::negated(vertex_normal);
            }
            binormal_vector = engine::normalized(frame.rotate_vector({.x = 0, .y = 0, .z = -1}));
            engine::cross_dispatched(binormal_vector, vertex_normal, tangent_vector);
            tangent_vector = engine::normalized(tangent_vector);
        }
        builder->normal = vertex_normal;
        builder->binormal = binormal_vector;
        builder->tangent = tangent_vector;
        builder->texture_coordinate = texture_coordinates[slot];
        builder->add_vertex(position);
    }
    builder->has_tangent_space = previous_tangent_space;
}

void CapTemplate::add_cap(CreationMeshBuilder* builder, ProfileRingSetup const& setup, Matrix const& frame, bool flipped) const {
    ASSERT((setup.flags & profile_ring_flag::CAP) != 0);
    add_ring(builder, setup, frame);
    add_faces(builder, flipped);
}

engine::Matrix3x3<float> texture_basis(Vector3 const& normal, bool alternative_axis) {
    engine::Matrix3x3<float> basis;
    basis.set_identity();
    auto const squared_length = normal.x * normal.x + normal.y * normal.y + normal.z * normal.z;
    if (static_cast<double>(squared_length) <= 0.01) {
        return basis;
    }
    Vector3 const magnitude = {.x = std::fabs(normal.x), .y = std::fabs(normal.y), .z = std::fabs(normal.z)};
    Vector3 tangent;
    Vector3 bitangent;
    if (static_cast<double>(magnitude.z) > 0.6 || !(static_cast<double>(magnitude.x) <= 0.6)) {
        engine::cross_dispatched({.x = 0, .y = 1, .z = 0}, normal, tangent);
        tangent = engine::normalized(tangent);
        engine::cross_dispatched(normal, tangent, bitangent);
    } else if (alternative_axis && !(static_cast<double>(magnitude.y) <= 0.6)) {
        bitangent = {.x = 0, .y = 0, .z = 1};
        engine::cross_dispatched(normal, bitangent, tangent);
        tangent = engine::negated(tangent);
    } else {
        engine::perpendicular(normal, true, tangent);
        engine::cross_dispatched(normal, tangent, bitangent);
    }
    basis.columns = {{{tangent.x, bitangent.x, normal.x}, {tangent.y, bitangent.y, normal.y}, {tangent.z, bitangent.z, normal.z}}};
    return basis;
}

void CreationMeshBuilder::add_box_beam(engine::RefObject* material, BoxBeamOption const& options, Vector3 const& from, Vector3 const& to, float width,
                                       float height, float roll, bool has_start_up, Vector3 const& start_up, bool has_end_up, Vector3 const& end_up) {
    auto const option_bits = options;
    Matrix start_frame;
    frame_between_points(from, to, start_frame, nullptr, nullptr, roll);
    auto end_frame = start_frame;
    end_frame.rows[0][3] = to.x;
    end_frame.rows[1][3] = to.y;
    end_frame.rows[2][3] = to.z;
    BoxTexture texture;
    if (has_flag(option_bits, BoxBeamOption::noisy_texture)) {
        auto const translation = doubled_translation();
        auto const cell_x = static_cast<std::int32_t>(std::floor(translation.x));
        auto const cell_y = static_cast<std::int32_t>(std::floor(translation.y));
        auto const cell_z = static_cast<std::int32_t>(std::floor(translation.z));
        texture.offset_u = engine::value_noise_lattice(cell_x, cell_y, cell_z) * 0.5f + 0.5f;
        texture.offset_v = engine::value_noise_lattice(cell_y, cell_z, cell_x) * 0.5f + 0.5f;
        texture.mirrored = engine::value_noise_lattice(cell_z, cell_x, cell_y) >= 0;
    }
    Vector3 start_plane;
    auto const has_start_plane = has_start_up && plane_of_up_vector(start_frame, from, to, start_up, start_plane);
    Vector3 end_plane;
    auto const has_end_plane = has_end_up && plane_of_up_vector(end_frame, from, to, end_up, end_plane);
    default_material = engine::IntrusivePointer<engine::RefObject>::retained(material);
    auto const section = box_section(option_bits, width, height);
    std::array<Vector3, 8> rotated_normals;
    for (std::int32_t index = 0; index != section.normal_count; ++index) {
        auto const& flat = section.normals[static_cast<std::size_t>(index)];
        rotated_normals[static_cast<std::size_t>(index)] = engine::normalized(start_frame.rotate_vector({.x = flat.x, .y = flat.y, .z = 0}));
    }
    auto const cuts_start = has_start_plane && std::fabs(start_plane.z) > MINIMUM_LENGTH;
    auto const cuts_end = has_end_plane && std::fabs(end_plane.z) > MINIMUM_LENGTH;
    std::array<Vector3, 12> start_ring;
    std::array<Vector3, 12> end_ring;
    for (std::int32_t index = 0; index != section.corner_count; ++index) {
        auto const& corner = section.corners[static_cast<std::size_t>(index)];
        auto const start_height = cuts_start ? plane_height(start_plane, corner.x, corner.y) : 0.0f;
        engine::transform_point_matrix4x3rm_dispatched(start_frame, {.x = corner.x, .y = corner.y, .z = start_height}, start_ring[static_cast<std::size_t>(index)]);
        auto const end_height = cuts_end ? plane_height(end_plane, corner.x, corner.y) : 0.0f;
        engine::transform_point_matrix4x3rm_dispatched(end_frame, {.x = corner.x, .y = corner.y, .z = end_height}, end_ring[static_cast<std::size_t>(index)]);
    }
    auto const first_vertex = vertex_count();
    auto const alternative_axis = has_flag(option_bits, BoxBeamOption::alternative_texture_axis);
    for (std::int32_t index = 0; index != section.vertex_count; ++index) {
        auto const& vertex_normal = rotated_normals[static_cast<std::size_t>(section.normal_indices[static_cast<std::size_t>(index)])];
        auto const corner = static_cast<std::size_t>(section.corner_indices[static_cast<std::size_t>(index)]);
        normal = vertex_normal;
        auto const basis = texture_basis(vertex_normal, alternative_axis);
        add_box_vertex(basis, texture, start_ring[corner]);
        add_box_vertex(basis, texture, end_ring[corner]);
    }
    for (std::int32_t index = 0; index != section.corner_count; ++index) {
        auto const& side = section.sides[static_cast<std::size_t>(index)];
        auto const start = side[0] * 2 + first_vertex;
        auto const end = first_vertex + side[1] * 2 + 1;
        add_face(start, side[1] * 2 + first_vertex, end, nullptr);
        add_face(start, end, first_vertex + 1 + side[0] * 2, nullptr);
    }
    if (has_flag(option_bits, BoxBeamOption::start_cap)) {
        Vector3 cap_normal;
        engine::triangle_normal(start_ring[2], start_ring[1], start_ring[0], cap_normal);
        normal = cap_normal;
        auto const basis = texture_basis(cap_normal, alternative_axis);
        auto const cap_first = vertex_count();
        for (std::int32_t index = 0; index != section.corner_count; ++index) {
            add_box_vertex(basis, texture, start_ring[static_cast<std::size_t>(index)]);
        }
        for (std::int32_t index = 0; index != section.corner_count - 2; ++index) {
            add_face(cap_first + index + 2, cap_first + index + 1, cap_first, nullptr);
        }
    }
    if (has_flag(option_bits, BoxBeamOption::end_cap)) {
        Vector3 cap_normal;
        engine::triangle_normal(end_ring[0], end_ring[1], end_ring[2], cap_normal);
        normal = cap_normal;
        auto const basis = texture_basis(cap_normal, alternative_axis);
        auto const cap_first = vertex_count();
        for (std::int32_t index = 0; index != section.corner_count; ++index) {
            add_box_vertex(basis, texture, end_ring[static_cast<std::size_t>(index)]);
        }
        for (std::int32_t index = 0; index != section.corner_count - 2; ++index) {
            add_face(cap_first, cap_first + index + 1, cap_first + index + 2, nullptr);
        }
    }
    default_material.reset();
}

void CreationMeshBuilder::add_profile_beam(engine::RefObject* material, ProfileBeamOption const& options, Vector3 const& from, Vector3 const& to,
                                           bool has_start_up, Vector3 const& start_up, bool has_end_up, Vector3 const& end_up, float width,
                                           float height, float thickness, float roll) {
    auto const option_bits = options;
    auto const chamfered = has_flag(option_bits, ProfileBeamOption::octagonal | ProfileBeamOption::chamfered);
    CapTemplate profile(SupportProfileShape::l_beam, chamfered, width, height, thickness, 0.0f);
    Matrix start_frame;
    frame_between_points(from, to, start_frame, nullptr, nullptr, roll);
    auto end_frame = start_frame;
    end_frame.rows[0][3] = to.x;
    end_frame.rows[1][3] = to.y;
    end_frame.rows[2][3] = to.z;
    float texture_offset_u = 0;
    float texture_offset_v = 0;
    if (has_flag(option_bits, ProfileBeamOption::noisy_texture)) {
        auto const translation = doubled_translation();
        auto const cell_x = static_cast<std::int32_t>(std::floor(translation.x));
        auto const cell_y = static_cast<std::int32_t>(std::floor(translation.y));
        auto const cell_z = static_cast<std::int32_t>(std::floor(translation.z));
        texture_offset_u = engine::value_noise_lattice(cell_x, cell_y, cell_z) * 0.5f + 0.5f;
        texture_offset_v = engine::value_noise_lattice(cell_y, cell_z, cell_x) * 0.5f + 0.5f;
        engine::value_noise_lattice(cell_z, cell_x, cell_y);
    }
    Vector3 start_plane;
    if (has_start_up) {
        plane_of_up_vector(start_frame, from, to, start_up, start_plane);
    }
    Vector3 end_plane;
    if (has_end_up) {
        plane_of_up_vector(end_frame, from, to, end_up, end_plane);
    }
    default_material = engine::IntrusivePointer<engine::RefObject>::retained(material);
    auto const texture_scale = static_cast<float>(profile.perimeter * 0x1.89d89ep-1);
    auto const delta_x = from.x - to.x;
    auto const delta_y = from.y - to.y;
    auto const delta_z = from.z - to.z;
    auto const length = std::sqrt(delta_x * delta_x + delta_y * delta_y + delta_z * delta_z);
    auto const first_vertex = vertex_count();
    ProfileRingSetup const start_ring = {.flags = 0,
                                         .plane_normal = {.x = 0, .y = 0, .z = 0},
                                         .texture_height_scale = 0,
                                         .texture_scale = {.x = texture_scale, .y = texture_scale},
                                         .texture_offset = {.x = texture_offset_u, .y = texture_offset_v}};
    profile.add_ring(this, start_ring, start_frame);
    auto const end_offset_v =
        static_cast<float>(static_cast<double>(length * texture_scale) / profile.perimeter + static_cast<double>(texture_offset_v));
    ProfileRingSetup const end_ring = {.flags = 0,
                                       .plane_normal = {.x = 0, .y = 0, .z = 0},
                                       .texture_height_scale = 0,
                                       .texture_scale = {.x = texture_scale, .y = texture_scale},
                                       .texture_offset = {.x = texture_offset_u, .y = end_offset_v}};
    profile.add_ring(this, end_ring, end_frame);
    engine::StandardFace face;
    face.material = engine::IntrusivePointer<engine::RefObject>::retained(material);
    for (std::int32_t index = 0; index < profile.side_count; ++index) {
        auto const first = profile.side_first_vertices[static_cast<std::size_t>(index)] + first_vertex;
        auto const second = first + 1;
        auto const across = second + profile.circle_vertex_count;
        face.vertices = {first, second, across};
        mesh->active_face_list()->add(face);
        face.vertices = {first, across, first + profile.circle_vertex_count};
        mesh->active_face_list()->add(face);
    }
    face.material.reset();
    ProfileRingSetup const cap_ring = {.flags = profile_ring_flag::CAP,
                                       .plane_normal = {.x = 0, .y = 0, .z = 0},
                                       .texture_height_scale = 0,
                                       .texture_scale = {.x = texture_scale, .y = texture_scale},
                                       .texture_offset = {.x = texture_offset_u, .y = texture_offset_v}};
    if (has_flag(option_bits, ProfileBeamOption::start_cap)) {
        profile.add_ring(this, cap_ring, start_frame);
        profile.add_faces(this, false);
    }
    if (has_flag(option_bits, ProfileBeamOption::end_cap)) {
        profile.add_ring(this, cap_ring, end_frame);
        profile.add_faces(this, true);
    }
    default_material.reset();
}
}
