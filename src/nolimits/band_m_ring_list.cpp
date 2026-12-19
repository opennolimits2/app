#include "nolimits/band_m_ring_list.hpp"

#include "engine/linear_algebra.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "engine/value_noise.hpp"
#include "nolimits/creation_mesh.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/ride.hpp"

#include <array>
#include <cmath>
#include <cstdint>

namespace nolimits {
namespace {
constexpr auto DIAGONAL_COMPONENT = 0.70710677f;

constexpr auto CHAMFER_HEIGHT = 0.015f;

constexpr auto CHAMFER_WIDTH = 0.1f;

struct RingNormals {
    engine::Vector3<float> right;
    engine::Vector3<float> up;
    engine::Vector3<float> left;
    engine::Vector3<float> down;
};

struct RingContext {
    BandMRingList& list;
    engine::Matrix4x3rm<float> const& frame;
    float horizontal_offset;
    float vertical_center;
    float vertical_extent;
    float half_extent;
    float ring_fraction;
    RingNormals normals;

    engine::Vector3<float> append_position(float x, float y) const;
    void append_texture_coordinate(float u) const;
    void append_chamfered_profile() const;
    void append_rounded_profile() const;
    void append_plain_profile() const;

private:
    static float perimeter_parameter(float distance, float first_side, float second_side);
};

struct DiagonalNormals {
    engine::Vector3<float> right_down;
    engine::Vector3<float> right_up;
    engine::Vector3<float> left_up;
    engine::Vector3<float> left_down;
};

float RingContext::perimeter_parameter(float distance, float first_side, float second_side) {
    if (distance <= first_side) {
        auto const ratio = distance / first_side;
        return ratio > 0.0f ? std::fmin(ratio, 1.0f) : 0.0f;
    }
    if (second_side + first_side >= distance) {
        auto const ratio = (distance - first_side) / second_side;
        return ratio > 0.0f ? std::fmin(ratio, 1.0f) + 1.0f : 1.0f;
    }
    if (first_side * 2.0f + second_side >= distance) {
        auto const ratio = (distance - first_side - second_side) / first_side;
        return ratio > 0.0f ? std::fmin(ratio, 1.0f) + 2.0f : 2.0f;
    }
    auto const ratio = (first_side * -2.0f + distance - second_side) / second_side;
    return ratio > 0.0f ? std::fmin(ratio, 1.0f) + 3.0f : 3.0f;
}

engine::Vector3<float> RingContext::append_position(float x, float y) const {
    engine::Vector3<float> const local = {.x = x, .y = y, .z = 0.0f};
    engine::Vector3<float> position;
    engine::transform_point_matrix4x3rm_dispatched(frame, local, position);
    list.positions.push_back(position);
    return position;
}

void RingContext::append_texture_coordinate(float u) const {
    list.texture_coordinates.push_back({.x = u, .y = ring_fraction});
}

struct TextureRun {
    float texture_scale;
    float length = 0.0f;
    float accumulated = 0.0f;

    float first_step(engine::Vector3<float> const& position, engine::Vector3<float> const& from) {
        length = distance_between(position, from);
        return -length * texture_scale - accumulated;
    }

    float step(engine::Vector3<float> const& position, engine::Vector3<float> const& from) {
        accumulated = length * texture_scale + accumulated;
        length = distance_between(position, from);
        return -length * texture_scale - accumulated;
    }

private:
    static float distance_between(engine::Vector3<float> const& current, engine::Vector3<float> const& previous) {
        auto const x = current.x - previous.x;
        auto const y = current.y - previous.y;
        auto const z = current.z - previous.z;
        return std::sqrt(x * x + y * y + z * z);
    }
};

void RingContext::append_chamfered_profile() const {
    auto const right = list.half_width + horizontal_offset;
    auto const lower = vertical_center - half_extent;
    auto const lower_chamfer = lower + CHAMFER_HEIGHT;
    auto const upper = half_extent + vertical_center;
    auto const upper_chamfer = upper + -CHAMFER_HEIGHT;
    auto const left = horizontal_offset - list.half_width;
    auto const right_inner = right + -CHAMFER_WIDTH;
    auto const left_inner = left + CHAMFER_WIDTH;
    auto const first = append_position(right, lower);
    list.normals.push_back(normals.right);
    list.texture_coordinates.push_back({.x = -0.0f, .y = ring_fraction});
    TextureRun run = {.texture_scale = list.texture_scale};
    auto const second = append_position(right, lower_chamfer);
    list.normals.push_back(normals.up);
    append_texture_coordinate(run.first_step(second, first));
    auto const third = append_position(right_inner, lower_chamfer);
    list.normals.push_back(normals.right);
    append_texture_coordinate(run.step(third, second));
    auto const fourth = append_position(right_inner, upper_chamfer);
    list.normals.push_back(normals.down);
    append_texture_coordinate(run.step(fourth, third));
    auto const fifth = append_position(right, upper_chamfer);
    list.normals.push_back(normals.right);
    append_texture_coordinate(run.step(fifth, fourth));
    auto const sixth = append_position(right, upper);
    list.normals.push_back(normals.up);
    append_texture_coordinate(run.step(sixth, fifth));
    auto const seventh = append_position(left, upper);
    list.normals.push_back(normals.left);
    append_texture_coordinate(run.step(seventh, sixth));
    auto const eighth = append_position(left, upper_chamfer);
    list.normals.push_back(normals.down);
    append_texture_coordinate(run.step(eighth, seventh));
    auto const ninth = append_position(left_inner, upper_chamfer);
    list.normals.push_back(normals.left);
    append_texture_coordinate(run.step(ninth, eighth));
    auto const tenth = append_position(left_inner, lower_chamfer);
    list.normals.push_back(normals.up);
    append_texture_coordinate(run.step(tenth, ninth));
    auto const eleventh = append_position(left, lower_chamfer);
    list.normals.push_back(normals.left);
    append_texture_coordinate(run.step(eleventh, tenth));
    auto const twelfth = append_position(left, lower);
    list.normals.push_back(normals.down);
    append_texture_coordinate(run.step(twelfth, eleventh));
    append_texture_coordinate(run.step(twelfth, first));
}

void RingContext::append_rounded_profile() const {
    auto const width = list.half_width + list.half_width;
    auto const limited = width > vertical_extent ? vertical_extent : width;
    auto const corner = std::fmin(limited * 0.333f, 0.012f);
    auto const diagonal_offset = corner * -DIAGONAL_COMPONENT;
    auto const inset = corner + diagonal_offset;
    DiagonalNormals const diagonals = {.right_down = frame.rotate_vector({.x = DIAGONAL_COMPONENT, .y = -DIAGONAL_COMPONENT, .z = 0.0f}),
                                       .right_up = frame.rotate_vector({.x = DIAGONAL_COMPONENT, .y = DIAGONAL_COMPONENT, .z = 0.0f}),
                                       .left_up = frame.rotate_vector({.x = -DIAGONAL_COMPONENT, .y = DIAGONAL_COMPONENT, .z = 0.0f}),
                                       .left_down = frame.rotate_vector({.x = -DIAGONAL_COMPONENT, .y = -DIAGONAL_COMPONENT, .z = 0.0f})};
    auto const right = list.half_width + horizontal_offset;
    auto const lower = vertical_center - half_extent;
    auto const lower_inset = lower + inset;
    append_position(right - inset, lower_inset);
    list.normals.push_back(diagonals.right_down);
    auto const doubled_corner = corner * -2.0f;
    auto const horizontal_straight = list.half_width * 2.0f + doubled_corner;
    auto const vertical_straight = half_extent * 2.0f + doubled_corner;
    auto const arc = corner * 1.5707964f;
    auto const second_side = arc + horizontal_straight;
    auto const first_side = arc + vertical_straight;
    auto const texture_scale = list.texture_scale;
    auto const linear = list.linear_texture;
    auto const coordinate = [&](float distance) { return linear ? distance * texture_scale : perimeter_parameter(distance, first_side, second_side); };
    auto const arc_double = static_cast<double>(arc);
    auto const vertical_double = static_cast<double>(vertical_straight);
    auto const horizontal_double = static_cast<double>(horizontal_straight);
    append_texture_coordinate(coordinate(arc * 0.0f));
    append_position(right, lower + corner);
    list.normals.push_back(normals.right);
    append_texture_coordinate(coordinate(arc * 0.5f));
    auto const upper = half_extent + vertical_center;
    append_position(right, upper - corner);
    list.normals.push_back(normals.right);
    append_texture_coordinate(coordinate(static_cast<float>(arc_double * 0.5 + vertical_double)));
    append_position(right - inset, upper - inset);
    list.normals.push_back(diagonals.right_up);
    append_texture_coordinate(coordinate(first_side));
    append_position(right - corner, upper);
    list.normals.push_back(normals.up);
    auto const first_run = arc_double * 1.5 + vertical_double;
    append_texture_coordinate(coordinate(static_cast<float>(first_run)));
    auto const left = horizontal_offset - list.half_width;
    append_position(corner + left, upper);
    list.normals.push_back(normals.up);
    append_texture_coordinate(coordinate(static_cast<float>(first_run + horizontal_double)));
    append_position(inset + left, upper - inset);
    list.normals.push_back(diagonals.left_up);
    append_texture_coordinate(coordinate(static_cast<float>((arc_double * 2.0 + vertical_double) + horizontal_double)));
    append_position(left, upper - corner);
    list.normals.push_back(normals.left);
    append_texture_coordinate(coordinate(static_cast<float>((arc_double * 2.5 + vertical_double) + horizontal_double)));
    append_position(left, lower + corner);
    list.normals.push_back(normals.left);
    auto const doubled_vertical = vertical_straight + vertical_straight;
    auto const doubled_vertical_double = static_cast<double>(doubled_vertical);
    append_texture_coordinate(coordinate(static_cast<float>((arc_double * 2.5 + doubled_vertical_double) + horizontal_double)));
    append_position(inset + left, lower_inset);
    list.normals.push_back(diagonals.left_down);
    append_texture_coordinate(coordinate(horizontal_straight + (arc * 3.0f + doubled_vertical)));
    append_position(corner + left, lower);
    list.normals.push_back(normals.down);
    auto const lower_run = arc_double * 3.5 + doubled_vertical_double;
    append_texture_coordinate(coordinate(static_cast<float>(lower_run + horizontal_double)));
    append_position(right - corner, lower);
    list.normals.push_back(normals.down);
    auto const doubled_horizontal_double = static_cast<double>(horizontal_straight + horizontal_straight);
    append_texture_coordinate(coordinate(static_cast<float>(lower_run + doubled_horizontal_double)));
    append_texture_coordinate(coordinate(static_cast<float>((arc_double * 4.0 + doubled_vertical_double) + doubled_horizontal_double)));
}

void RingContext::append_plain_profile() const {
    auto const width = list.half_width + list.half_width;
    auto const right = list.half_width + horizontal_offset;
    auto const lower = vertical_center - half_extent;
    append_position(right, lower);
    list.normals.push_back(normals.right);
    auto const height = half_extent + half_extent;
    auto const linear = list.linear_texture;
    auto const texture_scale = list.texture_scale;
    auto const coordinate = [&](float distance) { return linear ? distance * texture_scale : perimeter_parameter(distance, height, width); };
    append_texture_coordinate(linear ? texture_scale * 0.0f : perimeter_parameter(0.0f, height, width));
    auto const upper = half_extent + vertical_center;
    append_position(right, upper);
    list.normals.push_back(normals.up);
    append_texture_coordinate(coordinate(height));
    auto const left = horizontal_offset - list.half_width;
    append_position(left, upper);
    list.normals.push_back(normals.left);
    auto const half_perimeter = height + width;
    append_texture_coordinate(coordinate(half_perimeter));
    append_position(left, lower);
    list.normals.push_back(normals.down);
    append_texture_coordinate(coordinate(height * 2.0f + width));
    append_texture_coordinate(coordinate(height * 2.0f + (width + width)));
}
}

std::uint64_t BandMRingList::unsigned_remainder(std::uint64_t dividend, std::uint32_t divisor) {
    auto const quotient = divisor == 0 ? std::uint64_t{0} : dividend / divisor;
    return dividend - quotient * divisor;
}

void BandMRingList::append_frame_entry(engine::Matrix4x3rm<float> const& frame, float horizontal_offset, float vertical_center, std::uint64_t group_remainder) {
    auto const frame_copy = frame;
    auto variant = previous_variant;
    if (group_remainder == 0) {
        auto const seed_position = engine::Vector3<float>{.x = horizontal_offset, .y = vertical_center, .z = 0.0f};
        engine::Vector3<float> seed;
        engine::transform_point_matrix4x3rm_dispatched(frame, seed_position, seed);
        auto const noise =
            engine::value_noise_lattice(static_cast<std::int32_t>(std::floor(seed.x + seed.x)), static_cast<std::int32_t>(std::floor(seed.y + seed.y)),
                                      static_cast<std::int32_t>(std::floor(seed.z + seed.z)));
        auto const scaled = static_cast<std::int32_t>(std::floor((noise * 0.5f + 0.5f) * 4.0f));
        auto candidate = scaled < 3 ? scaled : 3;
        candidate = candidate > 0 ? candidate : 0;
        variant = candidate == previous_variant ? ((candidate + 1) & 3) : candidate;
        previous_variant = variant;
    }
    auto const color = 0xffffffU | ((static_cast<std::uint32_t>(sky_light_alpha) & 0xffU) << 24);
    frames.push_back({.matrix = frame_copy, .color = color, .variant = variant});
}

void BandMRingList::append_ring(engine::Matrix4x3rm<float> const* frame, float horizontal_offset, float vertical_center, float vertical_extent) {
    auto const frame_count = frames.size();
    auto const ring_mode = static_cast<std::uint32_t>(this->ring_mode);
    auto const group_remainder = unsigned_remainder(frame_count, ring_mode);
    append_frame_entry(*frame, horizontal_offset, vertical_center, group_remainder);
    auto const half_extent = vertical_extent * 0.5f;
    RingNormals const normals = {.right = frame->rotate_vector({.x = 1.0f, .y = 0.0f, .z = 0.0f}),
                                 .up = frame->rotate_vector({.x = 0.0f, .y = 1.0f, .z = 0.0f}),
                                 .left = frame->rotate_vector({.x = -1.0f, .y = 0.0f, .z = 0.0f}),
                                 .down = frame->rotate_vector({.x = 0.0f, .y = -1.0f, .z = 0.0f})};
    auto const ring_fraction = static_cast<float>(unsigned_remainder(frame_count, ring_mode)) / static_cast<float>(ring_mode);
    RingContext const ring = {.list = *this,
                              .frame = *frame,
                              .horizontal_offset = horizontal_offset,
                              .vertical_center = vertical_center,
                              .vertical_extent = vertical_extent,
                              .half_extent = half_extent,
                              .ring_fraction = ring_fraction,
                              .normals = normals};
    if (chamfered_profile) {
        ring.append_chamfered_profile();
        return;
    }
    if (rounded_profile) {
        ring.append_rounded_profile();
        return;
    }
    ring.append_plain_profile();
}

namespace {
constexpr auto LOWEST_EDGE = 0.06f;

constexpr auto LOW_EDGE = 0.12f;

constexpr auto HIGH_EDGE = 0.88f;

constexpr auto HIGHEST_EDGE = 0.94f;

constexpr auto TEXTURE_BLEND = 0.39999998f;

constexpr auto TEXTURE_OFFSET = 0.6f;

constexpr auto TEXTURE_THIRD = 0.3f;

struct EdgePair {
    float current = 0;
    float next = 0;
};

constexpr std::array<EdgePair, 12> WIDE_EDGES = {{
    {LOW_EDGE, LOW_EDGE},
    {LOW_EDGE, LOW_EDGE},
    {LOW_EDGE, HIGH_EDGE},
    {HIGH_EDGE, HIGH_EDGE},
    {HIGH_EDGE, HIGH_EDGE},
    {1.0f, 1.0f},
    {HIGH_EDGE, HIGH_EDGE},
    {HIGH_EDGE, HIGH_EDGE},
    {HIGH_EDGE, LOW_EDGE},
    {LOW_EDGE, LOW_EDGE},
    {LOW_EDGE, LOW_EDGE},
    {0.0f, 0.0f},
}};

constexpr std::array<EdgePair, 12> ROUNDED_EDGES = {{
    {LOWEST_EDGE, LOW_EDGE},
    {LOW_EDGE, HIGH_EDGE},
    {HIGH_EDGE, HIGHEST_EDGE},
    {HIGHEST_EDGE, 1.0f},
    {1.0f, 1.0f},
    {1.0f, HIGHEST_EDGE},
    {HIGHEST_EDGE, HIGH_EDGE},
    {HIGH_EDGE, LOW_EDGE},
    {LOW_EDGE, LOWEST_EDGE},
    {LOWEST_EDGE, 0.0f},
    {0.0f, 0.0f},
    {0.0f, LOWEST_EDGE},
}};

constexpr std::array<EdgePair, 4> NARROW_EDGES = {{
    {LOW_EDGE, HIGH_EDGE},
    {1.0f, 1.0f},
    {HIGH_EDGE, LOW_EDGE},
    {0.0f, 0.0f},
}};
}

float BandMRingList::quadrant_shifted(float coordinate, std::int32_t quadrant) {
    auto const three_quarters = coordinate + 0.75f;
    auto const half = coordinate + 0.5f;
    auto const quarter = coordinate + 0.25f;
    auto result = quadrant != 1 ? coordinate : quarter;
    result = quadrant == 2 ? half : result;
    result = quadrant == 3 ? three_quarters : result;
    return result;
}

void BandMRingList::apply_smooth_normal(CreationMeshBuilder* builder, std::uint64_t normal_index, engine::Matrix4x3rm<float> const& frame,
                                        bool flipped) const {
    builder->normal = normals[normal_index];
    builder->apply_binormal(engine::negated_depth_axis(frame), flipped);
}

void BandMRingList::apply_texture(CreationMeshBuilder* builder, std::uint64_t texture_index, std::uint64_t column, BandMRingFrame const& frame,
                                  bool at_end, float second_coordinate) const {
    auto const coordinate = texture_coordinate(&texture_coordinates[texture_index], static_cast<std::int32_t>(column), frame.variant, at_end);
    builder->texture_coordinate = coordinate;
    builder->second_texture_coordinate = {.x = second_coordinate, .y = 0.0f};
}

void BandMRingList::add_cap_texture(CreationMeshBuilder* builder, engine::Matrix4x3rm<float> const& inverse, engine::Vector3<float> const& point,
                                    float random_u, float random_v, engine::Vector3<float>& transformed) const {
    engine::transform_point_matrix4x3rm_dispatched(inverse, point, transformed);
    auto const texture_x = (transformed.x + half_width) * texture_scale + random_u;
    auto const texture_y = (half_width + transformed.y) * texture_scale + random_v;
    builder->texture_coordinate = {.x = texture_x, .y = texture_y};
}

void BandMRingList::add_start_cap(CreationMeshBuilder* builder, engine::RefObject* material, std::uint64_t ring_size, engine::Vector3<float>& second_current) {
    engine::Matrix4x3rm<float> inverse;
    frames[0].matrix.invert_affine_into(inverse);
    auto const random_u = static_cast<float>(engine::random_fraction());
    auto const random_v = static_cast<float>(engine::random_fraction());
    for (std::uint64_t offset = 0; offset != ring_size - 2; ++offset) {
        auto a = positions[0];
        auto b = positions[offset + 1];
        auto c = positions[offset + 2];
        builder->second_texture_coordinate = {.x = 0.0f, .y = 0.0f};
        builder->color = frames[0].color;
        builder->set_normal_from_triangle(a, b, c);
        auto const& frame = frames[0].matrix;
        builder->apply_binormal({.x = frame.rows[0][0], .y = frame.rows[1][0], .z = frame.rows[2][0]}, false);
        engine::Vector3<float> transformed;
        add_cap_texture(builder, inverse, a, random_u, random_v, transformed);
        auto const first = builder->add_vertex(a);
        add_cap_texture(builder, inverse, b, random_u, random_v, transformed);
        auto const second = builder->add_vertex(b);
        add_cap_texture(builder, inverse, c, random_u, random_v, transformed);
        second_current = transformed;
        auto const third = builder->add_vertex(c);
        builder->add_face(first, second, third, material);
    }
}

void BandMRingList::add_end_cap(CreationMeshBuilder* builder, engine::RefObject* material, std::uint64_t ring_size, std::uint64_t ring_count,
                                engine::Vector3<float>& second_current) {
    auto const& last_frame = frames[ring_count - 1];
    engine::Matrix4x3rm<float> inverse;
    last_frame.matrix.invert_affine_into(inverse);
    auto const random_u = static_cast<float>(engine::random_fraction());
    auto const random_v = static_cast<float>(engine::random_fraction());
    auto const base = (ring_count - 1) * ring_size;
    for (std::uint64_t offset = 0; offset != ring_size - 2; ++offset) {
        auto a = positions[base];
        auto b = positions[base + offset + 1];
        auto c = positions[base + offset + 2];
        builder->second_texture_coordinate = {.x = 0.0f, .y = 0.0f};
        builder->color = last_frame.color;
        builder->set_normal_from_triangle(c, b, a);
        auto const& frame = last_frame.matrix;
        builder->apply_binormal({.x = -frame.rows[0][0], .y = -frame.rows[1][0], .z = -frame.rows[2][0]}, false);
        engine::Vector3<float> transformed;
        add_cap_texture(builder, inverse, c, random_u, random_v, transformed);
        auto const first = builder->add_vertex(c);
        add_cap_texture(builder, inverse, b, random_u, random_v, transformed);
        auto const second = builder->add_vertex(b);
        add_cap_texture(builder, inverse, a, random_u, random_v, transformed);
        second_current = transformed;
        auto const third = builder->add_vertex(a);
        builder->add_face(first, second, third, material);
    }
}

engine::Vector2<float> BandMRingList::texture_coordinate(engine::Vector2<float> const* coordinate, std::int32_t side, std::int32_t quadrant,
                                                       bool at_end) const {
    auto u = coordinate->x;
    auto v = coordinate->y;
    if (chamfered_profile || linear_texture) {
        v = (at_end && v == 0.0f) ? 1.0f : v;
        return {.x = quadrant_shifted(u, quadrant), .y = v};
    }
    auto const unsigned_side = static_cast<std::uint32_t>(side);
    auto mapped = unsigned_side;
    if (rounded_profile) {
        mapped = unsigned_side < 3 ? 0U : (unsigned_side - 3 < 3 ? 1U : (unsigned_side - 6 < 3 ? 2U : 3U));
    }
    if (!alternate_texture_layout) {
        switch (mapped) {
        case 0:
            u = (1.0f - u) * 0.0625f + 0.1875f;
            break;
        case 1:
            u = (2.0f - u) * 0.0625f + 0.125f;
            break;
        case 2:
            u = (3.0f - u) * 0.0625f + 0.0625f;
            break;
        case 3:
            u = (4.0f - u) * 0.0625f + 0.0f;
            break;
        default:
            break;
        }
        u = quadrant_shifted(u, quadrant);
        v = (at_end && v == 0.0f) ? 1.0f : v;
        return {.x = u, .y = v};
    }
    if (mirrored == 0) {
        switch (mapped) {
        case 0:
            u = (1.0f - u) * TEXTURE_THIRD;
            break;
        case 1:
            u = ((2.0f - u) * TEXTURE_BLEND + TEXTURE_OFFSET) * 0.5f;
            break;
        case 2:
            u = (3.0f - u) * TEXTURE_THIRD;
            break;
        case 3:
            u = ((4.0f - u) * TEXTURE_BLEND + TEXTURE_OFFSET) * 0.5f;
            break;
        default:
            break;
        }
    } else {
        switch (mapped) {
        case 0:
            u = (u * TEXTURE_BLEND + TEXTURE_OFFSET) * 0.5f;
            break;
        case 1:
            u = ((u + -1.0f) * TEXTURE_OFFSET) * 0.5f;
            break;
        case 2:
            u = ((u + -2.0f) * TEXTURE_BLEND + TEXTURE_OFFSET) * 0.5f;
            break;
        case 3:
            u = ((u + -3.0f) * TEXTURE_OFFSET) * 0.5f;
            break;
        default:
            break;
        }
    }
    switch (static_cast<std::uint32_t>(quadrant)) {
    case 0:
        v = at_end ? 0.5f : 0.0f;
        break;
    case 1:
        v = at_end ? 1.0f : 0.5f;
        break;
    case 2:
        u = u + 0.5f;
        v = at_end ? 0.5f : 0.0f;
        break;
    case 3:
        u = u + 0.5f;
        v = at_end ? 1.0f : 0.5f;
        break;
    default:
        break;
    }
    return {.x = u, .y = v};
}

void BandMRingList::build_mesh(CreationMeshBuilder* builder, engine::RefObject* material, engine::RefObject* alternate_material) {
    std::uint64_t ring_size = 0xc;
    if (!chamfered_profile) {
        ring_size = !rounded_profile ? 4 : 0xc;
    }
    auto const position_count = positions.size();
    auto const saved_tangent_space = builder->has_tangent_space;
    builder->has_tangent_space = true;
    auto const ring_count = position_count / ring_size;
    auto normal_from_current_column = true;
    auto flipped = false;
    if (!chamfered_profile) {
        normal_from_current_column = !rounded_profile;
        flipped = mirrored != 0;
    }
    if (ring_count < 2) {
        builder->has_tangent_space = saved_tangent_space;
        return;
    }
    engine::Vector3<float> first_next;
    engine::Vector3<float> first_current;
    engine::Vector3<float> second_next;
    engine::Vector3<float> second_current;
    if (start_cap) {
        add_start_cap(builder, material, ring_size, second_current);
    }
    if (end_cap) {
        add_end_cap(builder, material, ring_size, ring_count, second_current);
    }
    auto const texture_stride = ring_size | 1;
    for (std::uint64_t column = 0; column != ring_size; ++column) {
        auto smooth_column = smooth_normals;
        auto face_material = material;
        EdgePair edges;
        if (chamfered_profile) {
            if (column < WIDE_EDGES.size()) {
                edges = WIDE_EDGES[column];
            }
        } else if (rounded_profile) {
            if (!smooth_normals) {
                smooth_column = column < 12 && ((0xb6dU >> column) & 1U) != 0;
            }
            if (column == 4 && alternate_material != nullptr) {
                face_material = alternate_material;
            }
            if (column < ROUNDED_EDGES.size()) {
                edges = ROUNDED_EDGES[column];
            }
        } else {
            if (column == 1 && alternate_material != nullptr) {
                face_material = alternate_material;
            }
            if (column < NARROW_EDGES.size()) {
                edges = NARROW_EDGES[column];
            }
        }
        auto const current_edge = inverted == 0 ? edges.current : 1.0f - edges.current;
        auto const next_edge = inverted == 0 ? edges.next : 1.0f - edges.next;
        auto const column_after = column + 1;
        if (ring_count - 1 == 0) {
            continue;
        }
        auto const next_column = column_after == ring_size ? 0 : column_after;
        auto const first_normal_index = normal_from_current_column ? column : next_column;
        auto const use_first_diagonal = (!rounded_profile || chamfered_profile)
                                            ? (column & 1) != 0
                                            : (column == 10 || column == 4);
        std::uint64_t normal_index_first = 0;
        std::uint64_t normal_index_current = 0;
        std::uint64_t texture_index_next = 0;
        std::uint64_t texture_index_current = 0;
        for (std::uint64_t ring = 0; ring != ring_count - 1; ++ring) {
            if (ring == 0) {
                first_next = positions[next_column];
                first_current = positions[column];
                normal_index_first = first_normal_index;
                texture_index_next = column_after;
                texture_index_current = column;
                normal_index_current = column;
            }
            auto const row_offset = (ring + 1) * ring_size;
            auto const second_next_index = row_offset + next_column;
            second_next = positions[second_next_index];
            auto const texture_index_second = (ring + 1) * texture_stride + column;
            auto const second_current_index = row_offset + column;
            second_current = positions[second_current_index];
            auto const normal_index_second_selected = normal_from_current_column ? second_current_index : second_next_index;
            auto const normal_index_second = second_current_index;
            auto const& frame = frames[ring];
            auto const& following_frame = frames[ring + 1];
            builder->color = frame.color;
            std::int32_t vertex_first;
            std::int32_t vertex_second;
            if (use_first_diagonal) {
                if (smooth_column) {
                    builder->normal = normals[normal_index_first];
                } else {
                    builder->set_normal_from_triangle(first_next, first_current, second_current);
                }
                builder->apply_binormal(engine::negated_depth_axis(frame.matrix), flipped);
                apply_texture(builder, texture_index_next, column, frame, false, next_edge);
                vertex_first = builder->add_vertex(first_next);
                if (smooth_column) {
                    apply_smooth_normal(builder, normal_index_current, frame.matrix, flipped);
                }
                apply_texture(builder, texture_index_current, column, frame, false, current_edge);
                vertex_second = builder->add_vertex(first_current);
                if (smooth_column) {
                    apply_smooth_normal(builder, normal_index_second, following_frame.matrix, flipped);
                }
                builder->color = following_frame.color;
                apply_texture(builder, texture_index_second, column, frame, true, current_edge);
                auto const vertex_third = builder->add_vertex(second_current);
                builder->add_face(vertex_first, vertex_second, vertex_third, face_material);
                if (smooth_column) {
                    builder->normal = normals[normal_index_second_selected];
                } else {
                    builder->set_normal_from_triangle(second_next, first_next, second_current);
                }
                builder->apply_binormal(engine::negated_depth_axis(following_frame.matrix), flipped);
                apply_texture(builder, texture_index_second + 1, column, frame, true, next_edge);
                vertex_first = builder->add_vertex(second_next);
                if (smooth_column) {
                    apply_smooth_normal(builder, normal_index_first, frame.matrix, flipped);
                }
                builder->color = frame.color;
                apply_texture(builder, texture_index_next, column, frame, false, next_edge);
                vertex_second = builder->add_vertex(first_next);
            } else {
                if (smooth_column) {
                    builder->normal = normals[normal_index_first];
                } else {
                    builder->set_normal_from_triangle(first_next, first_current, second_next);
                }
                builder->apply_binormal(engine::negated_depth_axis(frame.matrix), flipped);
                apply_texture(builder, texture_index_next, column, frame, false, next_edge);
                vertex_first = builder->add_vertex(first_next);
                if (smooth_column) {
                    apply_smooth_normal(builder, normal_index_current, frame.matrix, flipped);
                }
                apply_texture(builder, texture_index_current, column, frame, false, current_edge);
                vertex_second = builder->add_vertex(first_current);
                if (smooth_column) {
                    apply_smooth_normal(builder, normal_index_second_selected, following_frame.matrix, flipped);
                }
                builder->color = following_frame.color;
                apply_texture(builder, texture_index_second + 1, column, frame, true, next_edge);
                auto const vertex_third = builder->add_vertex(second_next);
                builder->add_face(vertex_first, vertex_second, vertex_third, face_material);
                if (smooth_column) {
                    builder->normal = normals[normal_index_second_selected];
                } else {
                    builder->set_normal_from_triangle(second_next, first_current, second_current);
                }
                builder->apply_binormal(engine::negated_depth_axis(following_frame.matrix), flipped);
                apply_texture(builder, texture_index_second + 1, column, frame, true, next_edge);
                vertex_first = builder->add_vertex(second_next);
                if (smooth_column) {
                    apply_smooth_normal(builder, normal_index_current, frame.matrix, flipped);
                }
                builder->color = frame.color;
                apply_texture(builder, texture_index_current, column, frame, false, current_edge);
                vertex_second = builder->add_vertex(first_current);
            }
            if (smooth_column) {
                apply_smooth_normal(builder, normal_index_second, following_frame.matrix, flipped);
            }
            builder->color = following_frame.color;
            apply_texture(builder, texture_index_second, column, frame, true, current_edge);
            auto const vertex_last = builder->add_vertex(second_current);
            builder->add_face(vertex_first, vertex_second, vertex_last, face_material);
            first_next = second_next;
            first_current = second_current;
            normal_index_first = normal_index_second_selected;
            normal_index_current = normal_index_second;
            texture_index_current = texture_index_second;
            texture_index_next = texture_index_second + 1;
        }
    }
    builder->has_tangent_space = saved_tangent_space;
}
}
