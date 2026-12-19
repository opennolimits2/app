#include "nolimits/final_render_element.hpp"

#include "engine/allege.hpp"
#include "engine/color.hpp"
#include "engine/engine_init_parameters.hpp"
#include "engine/face_list.hpp"
#include "engine/file_path.hpp"
#include "engine/graph_tools.hpp"
#include "engine/index_buffer.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/log_function.hpp"
#include "engine/material.hpp"
#include "engine/matrix.hpp"
#include "engine/matrix3x3.hpp"
#include "engine/model.hpp"
#include "engine/occlusion_culling.hpp"
#include "engine/render_list_node.hpp"
#include "engine/render_object.hpp"
#include "engine/render_object_buffer_node.hpp"
#include "engine/render_submission.hpp"
#include "engine/render_view.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/renderer_context_acquisition.hpp"
#include "engine/renderer_context_lock.hpp"
#include "engine/scalar_math.hpp"
#include "engine/shader.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/value_noise.hpp"
#include "engine/vector.hpp"
#include "engine/vertex_buffer.hpp"
#include "engine/vertex_buffer_writer.hpp"
#include "engine/vertex_conversion_scratch.hpp"
#include "nolimits/cap_template.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/coaster_style_settings.hpp"
#include "nolimits/creation_mesh.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/creation_mesh_builder_scope.hpp"
#include "nolimits/final_render_axes.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_catwalk_support.hpp"
#include "nolimits/final_render_create_rasc_input.hpp"
#include "nolimits/final_render_level_of_detail.hpp"
#include "nolimits/final_render_model_flags.hpp"
#include "nolimits/final_render_model_materials.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/final_render_static_object.hpp"
#include "nolimits/final_render_station_building.hpp"
#include "nolimits/final_render_support_flange.hpp"
#include "nolimits/final_render_support_tube.hpp"
#include "nolimits/material_cache.hpp"
#include "nolimits/material_texture_path.hpp"
#include "nolimits/park.hpp"
#include "nolimits/paths.hpp"
#include "nolimits/scoped_creation_mesh_builder.hpp"
#include "nolimits/section.hpp"
#include "nolimits/station_gate_extents.hpp"
#include "nolimits/station_layout.hpp"
#include "nolimits/station_overhangs.hpp"
#include "nolimits/station_parameters.hpp"
#include "nolimits/steel_catwalk.hpp"
#include "nolimits/support_beams_build.hpp"
#include "nolimits/support_footer_build.hpp"
#include "nolimits/support_level_geometry.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_distance.hpp"
#include "nolimits/track_lod_materials.hpp"
#include "nolimits/track_lod_mesh.hpp"
#include "nolimits/track_segment_build.hpp"
#include "nolimits/track_segmentation.hpp"
#include "nolimits/track_sky_light.hpp"
#include "nolimits/track_style.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <utility>
#include <vector>

namespace nolimits {
NLFinalRenderElement::NLFinalRenderElement() = default;

void NLFinalRenderElement::set_mesh_reference(engine::MeshBase* reference) {
    if (mesh_reference.get() == reference) {
        return;
    }
    mesh_reference = engine::IntrusivePointer<engine::MeshBase>::retained(reference);
}

void NLFinalRenderElement::clear_mesh_reference() {
    mesh_reference.reset();
}

NLFinalRenderElement::~NLFinalRenderElement() {
    engine::release_render_object_buffer_nodes(buffer_nodes);
    auto* node = render_list_node.next;
    while (node != nullptr) {
        auto* const following = node->next;
        node->next = nullptr;
        delete node;
        node = following;
    }
    render_list_node.next = nullptr;
    clear_mesh_reference();
}

namespace {
constexpr float RECESS_DEPTH = -0.003f;

constexpr float PROTRUSION_DEPTH = 0.008f;

constexpr float STRIP_OFFSET_UP = 0.05f;

constexpr float STRIP_OFFSET_DOWN = -0.05f;

constexpr std::uint32_t metal_flag_mask = 0xfffcffffU;

constexpr std::uint32_t metal_flag_bit = 0x10000U;

constexpr engine::Vector4<float> METAL_SURFACE_PARAMETERS = {.x = 1.0f, .y = 0.4f, .z = 0.0f, .w = 0.0f};

constexpr std::int32_t TOOTH_GROUP_SIZE = 3;

struct FrameNormals {
    engine::Vector3<float> up;
    engine::Vector3<float> down;
    engine::Vector3<float> right;
    engine::Vector3<float> left;
    engine::Vector3<float> forward;
    engine::Vector3<float> backward;
};

FrameNormals frame_normals(engine::Matrix4x3rm<float> const& frame) {
    return {
        .up = frame.rotate_vector(UP_AXIS),
        .down = frame.rotate_vector(DOWN_AXIS),
        .right = frame.rotate_vector(RIGHT_AXIS),
        .left = frame.rotate_vector(LEFT_AXIS),
        .forward = frame.rotate_vector(FORWARD_AXIS),
        .backward = frame.rotate_vector(BACKWARD_AXIS),
    };
}

struct AntirollShape {
    CreationMeshBuilder* builder;
    Track const* track;
    ChainParameters const* chain_parameters;
    engine::RefObject* material;
    engine::RefObject* metal;
    double track_length;
    double length;
    double from_distance;
    double to_distance;
    double width;
    double cover_inset;
    float top;
    float bottom;
    float ridge_lower;
    float ridge_middle;
    float ridge_upper;
    float ridge_top;
    bool cover;

    engine::Matrix4x3rm<float> track_frame(double position) const;
    void build_simple_pass(double horizontal_offset) const;
    void build_toothed_pass(double horizontal_offset) const;
};

engine::Matrix4x3rm<float> AntirollShape::track_frame(double position) const {
    engine::Matrix4x3rm<float> frame;
    track->single_precision_frame_at_distance(TrackTrace::center, position, true, frame);
    if (chain_parameters->inverted) {
        frame.rotate_locally_around_z(engine::radians(180.0f));
    }
    return frame;
}

void AntirollShape::build_simple_pass(double horizontal_offset) const {
    auto const count = segment_count(SegmentRounding::nearest, length, 1.0);
    if (count < 0) {
        return;
    }
    auto const left = static_cast<float>(width * -0.5 + horizontal_offset);
    auto const right = static_cast<float>(width * 0.5 + horizontal_offset);
    auto const limit = static_cast<std::int32_t>(static_cast<std::uint32_t>(count) + 1);
    std::int32_t index = 0;
    do {
        auto const position = segment_boundary_position(index, count, track_length, length, from_distance, to_distance);
        auto const frame = track_frame(position);
        auto first_corner = engine::Vector3<float>{.x = left, .y = top, .z = 0.0f};
        auto second_corner = engine::Vector3<float>{.x = right, .y = top, .z = 0.0f};
        auto third_corner = engine::Vector3<float>{.x = right, .y = bottom, .z = 0.0f};
        auto fourth_corner = engine::Vector3<float>{.x = left, .y = bottom, .z = 0.0f};
        first_corner = transformed_point(frame, first_corner);
        second_corner = transformed_point(frame, second_corner);
        third_corner = transformed_point(frame, third_corner);
        fourth_corner = transformed_point(frame, fourth_corner);
        auto const normals = frame_normals(frame);
        builder->color = sky_light_color(track->sky_light_factor_at(TrackTrace::center, position));
        if (index == 0) {
            builder->normal = normals.forward;
            builder->add_quad_at(fourth_corner, third_corner, second_corner, first_corner, material);
        }
        auto const first_vertex = builder->vertex_count();
        auto const texture_v = static_cast<float>(index) * 6.6666665f;
        builder->normal = normals.up;
        builder->texture_coordinate = {.x = 0.0f, .y = texture_v};
        builder->add_vertex(first_corner);
        builder->texture_coordinate = {.x = 1.0f, .y = texture_v};
        builder->add_vertex(second_corner);
        builder->normal = normals.right;
        builder->add_vertex(second_corner);
        builder->add_vertex(third_corner);
        builder->normal = normals.down;
        builder->add_vertex(third_corner);
        builder->add_vertex(fourth_corner);
        builder->normal = normals.left;
        builder->add_vertex(fourth_corner);
        builder->add_vertex(first_corner);
        if (index != 0) {
            builder->add_quad(first_vertex - 8, first_vertex - 7, first_vertex + 1, first_vertex, metal);
            builder->add_quad(first_vertex - 6, first_vertex - 5, first_vertex + 3, first_vertex + 2, material);
            builder->add_quad(first_vertex - 4, first_vertex - 3, first_vertex + 5, first_vertex + 4, material);
            builder->add_quad(first_vertex - 2, first_vertex - 1, first_vertex + 7, first_vertex + 6, material);
        }
        if (count == index) {
            builder->normal = normals.backward;
            builder->add_quad_at(first_corner, second_corner, third_corner, fourth_corner, material);
        }
        ++index;
    } while (limit != index);
}

struct CoverCarry {
    std::int32_t right_cover_two = -1;
    std::int32_t right_ring_two = -1;
    std::int32_t up_cover_one = -1;
    std::int32_t up_cover_two = -1;
    std::int32_t left_cover_one = -1;
    std::int32_t left_cover_zero = -1;
    std::int32_t right_cover_four = -1;
    std::int32_t right_cover_five = -1;
    std::int32_t up_cover_three = -1;
    std::int32_t up_cover_four = -1;
    std::int32_t left_cover_three = -1;
    std::int32_t left_ring_three = -1;
};

struct FanCarry {
    std::int32_t anchor = -1;
    std::int32_t left_edge = -1;
    std::int32_t right_edge = -1;
    std::int32_t top_edge = -1;
    std::int32_t strip_left = -1;
    std::int32_t strip_right = -1;
    std::int32_t bottom_first = -1;
    std::int32_t bottom_second = -1;
};

using ProfileRing = std::array<engine::Vector3<float>, 10>;

using CoverRing = std::array<engine::Vector3<float>, 6>;

void AntirollShape::build_toothed_pass(double horizontal_offset) const {
    auto const left_double = width * -0.5 + horizontal_offset;
    auto const inner_left = static_cast<float>(cover_inset + left_double);
    auto const left = static_cast<float>(left_double);
    auto const right_double = width * 0.5 + horizontal_offset;
    auto const inner_right = static_cast<float>(right_double - cover_inset);
    auto const right = static_cast<float>(right_double);
    ProfileRing const profile = {{
        {.x = inner_left, .y = bottom, .z = 0.0f},
        {.x = inner_right, .y = bottom, .z = 0.0f},
        {.x = inner_left, .y = ridge_lower, .z = 0.0f},
        {.x = inner_right, .y = ridge_lower, .z = 0.0f},
        {.x = inner_left, .y = ridge_middle, .z = 0.0f},
        {.x = inner_right, .y = ridge_middle, .z = 0.0f},
        {.x = inner_left, .y = ridge_upper, .z = RECESS_DEPTH},
        {.x = inner_right, .y = ridge_upper, .z = RECESS_DEPTH},
        {.x = inner_left, .y = ridge_top, .z = PROTRUSION_DEPTH},
        {.x = inner_right, .y = ridge_top, .z = PROTRUSION_DEPTH},
    }};
    CoverRing const cover_profile = {{
        {.x = left, .y = bottom, .z = 0.0f},
        {.x = left, .y = top, .z = 0.0f},
        {.x = inner_left, .y = top, .z = 0.0f},
        {.x = inner_right, .y = top, .z = 0.0f},
        {.x = right, .y = top, .z = 0.0f},
        {.x = right, .y = bottom, .z = 0.0f},
    }};
    auto const segment_total = segment_count(SegmentRounding::nearest, length, 0.05);
    auto const group_count = segment_total / TOOTH_GROUP_SIZE;
    auto const segments = (group_count > 1 ? group_count : 1) * TOOTH_GROUP_SIZE;
    auto const limit = segments + 1;
    CoverCarry cover_carry;
    FanCarry fan;
    std::int32_t index = 0;
    do {
        auto const position = segment_boundary_position(index, segments, track_length, length, from_distance, to_distance);
        auto const frame = track_frame(position);
        ProfileRing ring;
        for (std::size_t point = 0; point < ring.size(); ++point) {
            ring[point] = transformed_point(frame, profile[point]);
        }
        auto const group_remainder = static_cast<std::uint32_t>(index) % static_cast<std::uint32_t>(TOOTH_GROUP_SIZE);
        CoverRing cover_ring;
        if (cover && group_remainder == 0) {
            for (std::size_t point = 0; point < cover_ring.size(); ++point) {
                cover_ring[point] = transformed_point(frame, cover_profile[point]);
            }
        }
        auto const normals = frame_normals(frame);
        builder->color = sky_light_color(track->sky_light_factor_at(TrackTrace::center, position));
        auto const& bottom_first_source = cover ? cover_ring[0] : ring[0];
        auto const& bottom_second_source = cover ? cover_ring[5] : ring[1];
        if (group_remainder == 0) {
            if (index == 0) {
                if (cover) {
                    builder->normal = normals.right;
                    cover_carry.right_cover_two = builder->add_vertex(cover_ring[2]);
                    cover_carry.right_ring_two = builder->add_vertex(ring[2]);
                    builder->normal = normals.up;
                    cover_carry.up_cover_one = builder->add_vertex(cover_ring[1]);
                    cover_carry.up_cover_two = builder->add_vertex(cover_ring[2]);
                    builder->normal = normals.left;
                    cover_carry.left_cover_one = builder->add_vertex(cover_ring[1]);
                    cover_carry.left_cover_zero = builder->add_vertex(cover_ring[0]);
                    builder->normal = normals.forward;
                    builder->add_quad_at(cover_ring[1], cover_ring[0], ring[0], cover_ring[2], material);
                    builder->normal = normals.right;
                    cover_carry.right_cover_four = builder->add_vertex(cover_ring[4]);
                    cover_carry.right_cover_five = builder->add_vertex(cover_ring[5]);
                    builder->normal = normals.up;
                    cover_carry.up_cover_three = builder->add_vertex(cover_ring[3]);
                    cover_carry.up_cover_four = builder->add_vertex(cover_ring[4]);
                    builder->normal = normals.left;
                    cover_carry.left_cover_three = builder->add_vertex(cover_ring[3]);
                    cover_carry.left_ring_three = builder->add_vertex(ring[3]);
                    builder->normal = normals.forward;
                    builder->add_quad_at(cover_ring[3], ring[1], cover_ring[5], cover_ring[4], material);
                } else {
                    builder->normal = normals.left;
                    fan.anchor = builder->add_vertex(ring[0]);
                    fan.left_edge = builder->add_vertex(ring[2]);
                    builder->normal = normals.right;
                    fan.top_edge = builder->add_vertex(ring[1]);
                    fan.right_edge = builder->add_vertex(ring[3]);
                }
                auto const lowered_point =
                    transformed_point(frame, {.x = profile[5].x, .y = profile[5].y, .z = profile[5].z + STRIP_OFFSET_DOWN});
                builder->set_normal_from_triangle(ring[2], ring[3], lowered_point);
                builder->texture_coordinate = {.x = 0.0f, .y = 0.25f};
                fan.strip_left = builder->add_vertex(ring[2]);
                builder->texture_coordinate = {.x = 1.0f, .y = 0.25f};
                fan.strip_right = builder->add_vertex(ring[3]);
                builder->normal = normals.forward;
                builder->add_quad_at(ring[2], ring[0], ring[1], ring[3], material);
                builder->normal = normals.down;
                fan.bottom_first = builder->add_vertex(bottom_first_source);
                fan.bottom_second = builder->add_vertex(bottom_second_source);
            } else {
                if (cover) {
                    builder->normal = normals.right;
                    auto const right_cover_two = builder->add_vertex(cover_ring[2]);
                    auto const right_ring_two = builder->add_vertex(ring[2]);
                    builder->add_quad(cover_carry.right_cover_two, cover_carry.right_ring_two, right_ring_two, right_cover_two, material);
                    builder->normal = normals.up;
                    auto const up_cover_one = builder->add_vertex(cover_ring[1]);
                    auto const up_cover_two = builder->add_vertex(cover_ring[2]);
                    builder->add_quad(cover_carry.up_cover_one, cover_carry.up_cover_two, up_cover_two, up_cover_one, material);
                    builder->normal = normals.left;
                    auto const left_cover_one = builder->add_vertex(cover_ring[1]);
                    auto const left_cover_zero = builder->add_vertex(cover_ring[0]);
                    builder->add_quad(left_cover_one, left_cover_zero, cover_carry.left_cover_zero, cover_carry.left_cover_one, material);
                    builder->normal = normals.right;
                    auto const right_cover_four = builder->add_vertex(cover_ring[4]);
                    auto const right_cover_five = builder->add_vertex(cover_ring[5]);
                    builder->add_quad(cover_carry.right_cover_four, cover_carry.right_cover_five, right_cover_five, right_cover_four,
                                      material);
                    builder->normal = normals.up;
                    auto const up_cover_three = builder->add_vertex(cover_ring[3]);
                    auto const up_cover_four = builder->add_vertex(cover_ring[4]);
                    builder->add_quad(cover_carry.up_cover_three, cover_carry.up_cover_four, up_cover_four, up_cover_three, material);
                    builder->normal = normals.left;
                    auto const left_cover_three = builder->add_vertex(cover_ring[3]);
                    auto const left_ring_three = builder->add_vertex(ring[3]);
                    builder->add_quad(left_cover_three, left_ring_three, cover_carry.left_ring_three, cover_carry.left_cover_three, material);
                    cover_carry = {
                        .right_cover_two = right_cover_two,
                        .right_ring_two = right_ring_two,
                        .up_cover_one = up_cover_one,
                        .up_cover_two = up_cover_two,
                        .left_cover_one = left_cover_one,
                        .left_cover_zero = left_cover_zero,
                        .right_cover_four = right_cover_four,
                        .right_cover_five = right_cover_five,
                        .up_cover_three = up_cover_three,
                        .up_cover_four = up_cover_four,
                        .left_cover_three = left_cover_three,
                        .left_ring_three = left_ring_three,
                    };
                } else {
                    builder->normal = normals.left;
                    auto const ring_zero = builder->add_vertex(ring[0]);
                    auto const ring_two = builder->add_vertex(ring[2]);
                    auto const ring_eight = builder->add_vertex(ring[8]);
                    builder->add_face(fan.anchor, fan.left_edge, ring_eight, material);
                    builder->add_face(fan.anchor, ring_eight, ring_two, material);
                    builder->add_face(fan.anchor, ring_two, ring_zero, material);
                    builder->normal = normals.right;
                    auto const ring_one = builder->add_vertex(ring[1]);
                    fan.left_edge = ring_two;
                    auto const ring_three = builder->add_vertex(ring[3]);
                    auto const ring_nine = builder->add_vertex(ring[9]);
                    builder->add_face(ring_nine, fan.right_edge, fan.top_edge, material);
                    builder->add_face(ring_three, ring_nine, fan.top_edge, material);
                    builder->add_face(ring_one, ring_three, fan.top_edge, material);
                    fan.top_edge = ring_one;
                    fan.right_edge = ring_three;
                    fan.anchor = ring_zero;
                }
                builder->set_normal_from_triangle(ring[8], ring[9], ring[2]);
                builder->texture_coordinate = {.x = 0.0f, .y = 0.0f};
                auto const ring_eight = builder->add_vertex(ring[8]);
                builder->texture_coordinate = {.x = 1.0f, .y = 0.0f};
                auto const ring_nine = builder->add_vertex(ring[9]);
                builder->texture_coordinate = {.x = 0.0f, .y = 0.25f};
                auto const ring_two = builder->add_vertex(ring[2]);
                builder->texture_coordinate = {.x = 1.0f, .y = 0.25f};
                auto const ring_three = builder->add_vertex(ring[3]);
                builder->add_quad(ring_eight, ring_nine, ring_three, ring_two, metal);
                auto const recessed_point = transformed_point(frame, {.x = profile[6].x + 0.0f, .y = profile[6].y + 0.0f, .z = profile[6].z + STRIP_OFFSET_UP});
                builder->set_normal_from_triangle(ring[9], ring[8], recessed_point);
                builder->texture_coordinate = {.x = 0.0f, .y = 1.0f};
                auto const strip_eight = builder->add_vertex(ring[8]);
                builder->texture_coordinate = {.x = 1.0f, .y = 1.0f};
                auto const strip_nine = builder->add_vertex(ring[9]);
                builder->add_quad(fan.strip_left, fan.strip_right, strip_nine, strip_eight, metal);
                auto const lowered_point = transformed_point(frame, {.x = profile[5].x, .y = profile[5].y, .z = profile[5].z + STRIP_OFFSET_DOWN});
                builder->set_normal_from_triangle(ring[2], ring[3], lowered_point);
                builder->texture_coordinate = {.x = 0.0f, .y = 0.25f};
                fan.strip_left = builder->add_vertex(ring[2]);
                builder->texture_coordinate = {.x = 1.0f, .y = 0.25f};
                fan.strip_right = builder->add_vertex(ring[3]);
                builder->normal = normals.down;
                auto const bottom_first = builder->add_vertex(bottom_first_source);
                auto const bottom_second = builder->add_vertex(bottom_second_source);
                builder->add_quad(bottom_first, bottom_second, fan.bottom_second, fan.bottom_first, material);
                if (segments == index) {
                    builder->normal = normals.backward;
                    auto const end_ring_two = builder->add_vertex(ring[2]);
                    auto const end_ring_zero = builder->add_vertex(ring[0]);
                    auto const end_ring_one = builder->add_vertex(ring[1]);
                    auto const end_ring_three = builder->add_vertex(ring[3]);
                    builder->add_quad(end_ring_three, end_ring_one, end_ring_zero, end_ring_two, material);
                    if (cover) {
                        builder->normal = normals.backward;
                        builder->add_quad_at(cover_ring[4], cover_ring[5], ring[1], cover_ring[3], material);
                        builder->add_quad_at(cover_ring[2], ring[0], cover_ring[0], cover_ring[1], material);
                    }
                }
                fan.bottom_second = bottom_second;
                fan.bottom_first = bottom_first;
            }
        } else {
            auto const offset = static_cast<std::size_t>(group_remainder) * 2;
            if (!cover) {
                builder->normal = normals.left;
                auto const left_vertex = builder->add_vertex(ring[offset + 2]);
                builder->add_face(fan.anchor, fan.left_edge, left_vertex, material);
                builder->normal = normals.right;
                auto const right_vertex = builder->add_vertex(ring[offset + 3]);
                builder->add_face(right_vertex, fan.right_edge, fan.top_edge, material);
                fan.left_edge = left_vertex;
                fan.right_edge = right_vertex;
            }
            auto const near_start = engine::Vector3<float>{.x = profile[offset].x + 0.0f, .y = profile[offset].y + 0.0f, .z = profile[offset].z + STRIP_OFFSET_UP};
            auto const near_end = engine::Vector3<float>{.x = profile[offset + 1].x + 0.0f, .y = profile[offset + 1].y + 0.0f, .z = profile[offset + 1].z + STRIP_OFFSET_UP};
            auto const far_end = engine::Vector3<float>{.x = profile[offset + 5].x, .y = profile[offset + 5].y, .z = profile[offset + 5].z + STRIP_OFFSET_DOWN};
            auto const start_point = transformed_point(frame, near_start);
            auto const end_point = transformed_point(frame, near_end);
            auto const far_point = transformed_point(frame, far_end);
            builder->set_normal_from_triangle(start_point, end_point, far_point);
            auto const fraction = static_cast<float>(group_remainder) / 3.0f;
            auto const texture_v = (1.0f - fraction) * 0.25f + fraction;
            builder->texture_coordinate = {.x = 0.0f, .y = texture_v};
            auto const strip_left = builder->add_vertex(ring[offset + 2]);
            builder->texture_coordinate = {.x = 1.0f, .y = texture_v};
            auto const strip_right = builder->add_vertex(ring[offset + 3]);
            builder->add_quad(fan.strip_left, fan.strip_right, strip_right, strip_left, metal);
            fan.strip_right = strip_right;
            fan.strip_left = strip_left;
        }
        ++index;
    } while (limit != index);
}
}

void NLFinalRenderElement::build_antiroll_element(engine::JobState* context, PathTable* table, ModelColorDetail detail, NLCoaster* coaster,
                                                  Track const* track, NLSection const* section, CoasterStyleSettings* settings,
                                                  double from_distance, double to_distance, bool overridden, ChainParameters const* chain_parameters,
                                                  std::int32_t simplified, bool apply_instancing_flags) {
    engine::IntrusivePointer<engine::RefObject> material;
    std::uint16_t const material_options = overridden;
    if (coaster->style_settings.no_paint &&
        coaster->style->track_style->core.no_paint_metal) {
        material = cached_autometal_material(table, context, &material_options);
    } else {
        material = cached_autometal_color_material(table, context, settings->tie_color, &material_options);
    }
    engine::IntrusivePointer<engine::Material> metal{new engine::Material()};
    metal->flags = (metal->flags & metal_flag_mask) | metal_flag_bit;
    metal->color = 0xffc0c0c0U;
    metal->surface_parameters = METAL_SURFACE_PARAMETERS;
    {
        engine::FilePath wear_texture("base:data/coaster/chain/antirollbackwear2.png");
        metal->set_texture_moved(wear_texture);
    }
    if (overridden) {
        mark_material_unlit(metal.get());
    }
    ScopedCreationMeshBuilder scoped_builder;
    auto* const builder = scoped_builder.builder;
    auto const track_length = track->trace_length(TrackTrace::center);
    auto const closed_circuit = track->is_closed_circuit();
    auto const length = track_distance_ahead(closed_circuit, track->is_closed_circuit(), track_length, from_distance, to_distance);
    auto const inverted = chain_parameters->inverted;
    auto const antiroll_x = chain_parameters->antiroll_x;
    auto const antiroll_y = chain_parameters->antiroll_y;
    auto const antiroll_width = chain_parameters->antiroll_width;
    auto const antiroll_height = chain_parameters->antiroll_height;
    auto const cover = chain_parameters->cover_antiroll;
    auto horizontal_offset = !inverted ? antiroll_x : -antiroll_x;
    auto const mirrored = chain_parameters->double_antiroll && !(horizontal_offset == 0.0);
    auto const pass_count = mirrored ? 2 : 1;
    auto const has_tires = section->has_friction_tires();
    auto const lowered_height = antiroll_height + -0.01f;
    auto const scaled_height = antiroll_height * 0.9f;
    auto const reduced_height = lowered_height < scaled_height ? scaled_height : lowered_height;
    auto const vertical_offset = !inverted ? antiroll_y : -antiroll_y;
    auto const cover_height = cover ? reduced_height : antiroll_height;
    auto const skips_left = chain_parameters->antiroll_skip_left_when_tire;
    auto const right_not_skipped = !chain_parameters->antiroll_skip_right_when_tire;
    auto const neither_skipped = !chain_parameters->antiroll_skip_left_when_tire && !chain_parameters->antiroll_skip_right_when_tire;
    auto const cover_inset_source = static_cast<float>(antiroll_width * 0.15f);
    auto const cover_inset = cover ?static_cast<double>(cover_inset_source) : 0.0;
    auto const second_pass_skipped = has_tires && skips_left;
    auto const first_pass_enabled = !has_tires || (right_not_skipped && (mirrored || neither_skipped));
    AntirollShape shape = {
        .builder = builder,
        .track = track,
        .chain_parameters = chain_parameters,
        .material = material.get(),
        .metal = metal.get(),
        .track_length = track_length,
        .length = length,
        .from_distance = from_distance,
        .to_distance = to_distance,
        .width = antiroll_width,
        .cover_inset = cover_inset,
        .top = static_cast<float>(vertical_offset + antiroll_height),
        .bottom = static_cast<float>(vertical_offset),
        .cover = cover,
    };
    if (simplified != 0) {
        for (std::int32_t pass = 0; pass != pass_count; ++pass) {
            if (pass == 1) {
                if (second_pass_skipped) {
                    continue;
                }
                horizontal_offset = -horizontal_offset;
            } else if (!first_pass_enabled) {
                continue;
            }
            shape.build_simple_pass(horizontal_offset);
        }
    } else {
        auto const ridge_height = static_cast<float>(cover_height);
        auto const ridge_reduction = std::min(ridge_height * 0.58f, 0.03f);
        auto const lower_height = ridge_height - ridge_reduction;
        auto const lower_position = vertical_offset + static_cast<double>(lower_height);
        auto const remaining_height = ridge_height - lower_height;
        shape.ridge_lower = static_cast<float>(lower_position);
        shape.ridge_middle = static_cast<float>(lower_position + static_cast<double>(remaining_height * 0.6f));
        shape.ridge_upper = static_cast<float>(lower_position + static_cast<double>(remaining_height * 0.96f));
        shape.ridge_top = static_cast<float>(lower_position + static_cast<double>(remaining_height));
        for (std::int32_t pass = 0; pass != pass_count; ++pass) {
            if (pass == 1) {
                if (second_pass_skipped) {
                    continue;
                }
                horizontal_offset = -horizontal_offset;
            } else if (!first_pass_enabled) {
                continue;
            }
            shape.build_toothed_pass(horizontal_offset);
        }
    }
    builder->mesh->remove_unreferenced_vertices();
    apply_box_texture_mapping(static_cast<engine::MeshBase*>(builder->mesh.get()), {.scale = {.x = 5.0f, .y = 5.0f, .z = 5.0f}});
    {
        auto* const model = new engine::Model();
        engine::IntrusivePointer<engine::Model> model_holder{model};
        model->add_mesh(builder->mesh.get());
        model->update_material_list();
        FinalRenderModelFlags model_flags = {};
        model_flags.apply_level_of_detail_flags(detail);
        create_final_render_objects_from_model(context, table, model, settings, &model_flags,
                                               nullptr);
        engine::ShaderFlag attach_flags{};
        attach_model(context, table, model, &attach_flags, simplified, apply_instancing_flags);
    }
    material.reset();
    metal.reset();
    if (simplified == 0 && builder->mesh != nullptr) {
        auto const secondary_mesh = builder->mesh->create_secondary_mesh(false);
        set_mesh_reference(secondary_mesh.get());
    }
}

namespace {
engine::Vector3<float> transformed_plate_point(engine::Matrix4x3rm<float> const& frame, engine::Vector3<float> const& point) {
    engine::Vector3<float> result;
    engine::transform_point_matrix4x3rm(frame, point, result);
    return result;
}
}

void NLFinalRenderElement::build_base_plate_element(engine::JobState* context, PathTable* table, ModelColorDetail detail, NLCoaster* coaster,
                                                    Track const* track, CoasterStyleSettings* settings, std::uint16_t options, double from_distance,
                                                    double to_distance, ChainParameters const* chain_parameters, bool apply_instancing_flags) {
    engine::IntrusivePointer<engine::RefObject> material;
    if (coaster->style_settings.no_paint &&
        coaster->style->track_style->core.no_paint_metal) {
        std::uint16_t const material_options = options;
        material = cached_autometal_material(table, context, &material_options);
    } else {
        std::uint16_t const material_options = options;
        material = cached_autometal_color_material(table, context, settings->tie_color, &material_options);
    }
    ScopedCreationMeshBuilder scoped_builder;
    auto* const builder = scoped_builder.builder;
    auto const track_length = track->trace_length(TrackTrace::center);
    auto const closed_circuit = track->is_closed_circuit();
    auto const length = track_distance_ahead(closed_circuit, track->is_closed_circuit(), track_length, from_distance, to_distance);
    auto const inverted = chain_parameters->inverted;
    auto const base_plate_x = chain_parameters->base_plate_x;
    auto const base_plate_y = chain_parameters->base_plate_y;
    auto const base_plate_width = chain_parameters->base_plate_width;
    auto const base_plate_height = chain_parameters->base_plate_height;
    auto const offset_y = !inverted ? base_plate_y : -base_plate_y;
    auto const count = segment_count(SegmentRounding::nearest, length, 0.15);
    auto const offset_x = !inverted ?base_plate_x : -base_plate_x;
    if (count >= 0) {
        auto const left = static_cast<float>(base_plate_width * -0.5 + offset_x);
        auto const right = static_cast<float>(base_plate_width * 0.5 + offset_x);
        auto const top = static_cast<float>(offset_y + base_plate_height);
        auto const bottom = static_cast<float>(offset_y);
        auto const limit = static_cast<std::int32_t>(static_cast<std::uint32_t>(count) + 1);
        std::int32_t index = 0;
        do {
            auto const position = segment_boundary_position(index, count, track_length, length, from_distance, to_distance);
            engine::Matrix4x3rm<float> frame;
            track->single_precision_frame_at_distance(TrackTrace::center, position, true, frame);
            if (chain_parameters->inverted) {
                frame.rotate_locally_around_z(engine::radians(180.0f));
            }
            auto first_corner = engine::Vector3<float>{.x = left, .y = top, .z = 0.0f};
            auto second_corner = engine::Vector3<float>{.x = right, .y = top, .z = 0.0f};
            auto third_corner = engine::Vector3<float>{.x = right, .y = bottom, .z = 0.0f};
            auto fourth_corner = engine::Vector3<float>{.x = left, .y = bottom, .z = 0.0f};
            first_corner = transformed_plate_point(frame, first_corner);
            second_corner = transformed_plate_point(frame, second_corner);
            third_corner = transformed_plate_point(frame, third_corner);
            fourth_corner = transformed_plate_point(frame, fourth_corner);
            auto const up_normal = frame.rotate_vector(UP_AXIS);
            auto const down_normal = frame.rotate_vector(DOWN_AXIS);
            auto const right_normal = frame.rotate_vector(RIGHT_AXIS);
            auto const left_normal = frame.rotate_vector(LEFT_AXIS);
            auto const forward_normal = frame.rotate_vector(FORWARD_AXIS);
            auto const backward_normal = frame.rotate_vector(BACKWARD_AXIS);
            builder->color = sky_light_color(track->sky_light_factor_at(TrackTrace::center, position));
            if (index == 0) {
                builder->normal = forward_normal;
                builder->add_quad_at(fourth_corner, third_corner, second_corner, first_corner, material.get());
            }
            auto const first_vertex = builder->vertex_count();
            builder->normal = up_normal;
            builder->add_vertex(first_corner);
            builder->add_vertex(second_corner);
            builder->normal = right_normal;
            builder->add_vertex(second_corner);
            builder->add_vertex(third_corner);
            builder->normal = down_normal;
            builder->add_vertex(third_corner);
            builder->add_vertex(fourth_corner);
            builder->normal = left_normal;
            builder->add_vertex(fourth_corner);
            builder->add_vertex(first_corner);
            if (index != 0) {
                builder->add_quad(first_vertex - 8, first_vertex - 7, first_vertex + 1, first_vertex, material.get());
                builder->add_quad(first_vertex - 6, first_vertex - 5, first_vertex + 3, first_vertex + 2, material.get());
                builder->add_quad(first_vertex - 4, first_vertex - 3, first_vertex + 5, first_vertex + 4, material.get());
                builder->add_quad(first_vertex - 2, first_vertex - 1, first_vertex + 7, first_vertex + 6, material.get());
            }
            if (count == index) {
                builder->normal = backward_normal;
                builder->add_quad_at(first_corner, second_corner, third_corner, fourth_corner, material.get());
            }
            ++index;
        } while (limit != index);
    }
    builder->mesh->remove_unreferenced_vertices();
    apply_box_texture_mapping(static_cast<engine::MeshBase*>(builder->mesh.get()), {.scale = {.x = 5.0f, .y = 5.0f, .z = 5.0f}});
    {
        auto* const model = new engine::Model();
        engine::IntrusivePointer<engine::Model> model_holder{model};
        model->add_mesh(builder->mesh.get());
        model->update_material_list();
        FinalRenderModelFlags model_flags = {};
        model_flags.apply_level_of_detail_flags(detail);
        create_final_render_objects_from_model(context, table, model, settings, &model_flags,
                                               nullptr);
        engine::ShaderFlag attach_flags{};
        attach_model(context, table, model, &attach_flags, 0, apply_instancing_flags);
        if (builder->mesh != nullptr) {
            auto const secondary_mesh = builder->mesh->create_secondary_mesh(false);
            set_mesh_reference(secondary_mesh.get());
        }
    }
}

namespace {
void build_standard_bolt(engine::JobState* context, CreationMeshBuilder* builder, std::int32_t is_nut, bool is_second_variant) {
    auto const model = load_bolt_or_nut_model(context, is_nut, is_second_variant);
    if (model.get() == nullptr) {
        return;
    }
    auto const previous = builder->normalizes_vectors;
    builder->normalizes_vectors = true;
    engine::Vector3<float> const offset = {.x = 0, .y = 0, .z = 0};
    add_bolt_or_nut_mesh(model, builder, &offset, 1.0f);
    builder->normalizes_vectors = previous;
}
}

void NLFinalRenderElement::build_level_of_detail_element(engine::JobState* context, PathTable* style, void* extra, std::int32_t type,
                                                         std::int32_t level_of_detail) {
    ASSERT(level_of_detail < 1);
    CreationMeshBuilderScope builder_scope;
    auto* const builder = &builder_scope.builder;
    switch (type) {
    case 1:
        build_standard_bolt(context, builder, 0, false);
        break;
    case 2:
        build_standard_bolt(context, builder, 0, true);
        break;
    case 3:
        build_standard_bolt(context, builder, 1, false);
        break;
    case 4:
        build_standard_bolt(context, builder, 1, true);
        break;
    case 5:
        build_bolt_geometry_types_five_and_six(context, builder, false);
        break;
    case 6:
        build_bolt_geometry_types_five_and_six(context, builder, true);
        break;
    case 8:
        build_bolt_geometry_type_eight(context, builder);
        break;
    case 9:
        build_bolt_geometry_type_nine(context, builder);
        break;
    case 10:
        build_bolt_geometry_types_ten_and_eleven(context, builder, true);
        break;
    case 11:
        build_bolt_geometry_types_ten_and_eleven(context, builder, false);
        break;
    case 12:
        build_bolt_geometry_type_twelve(context, builder);
        break;
    default:
        build_bolt_geometry_default(context, builder);
        break;
    }
    auto* const model = new engine::Model();
    engine::IntrusivePointer<engine::Model> model_holder{model};
    model->add_mesh(builder->mesh.get());
    model->update_material_list();
    if (extra != nullptr) {
        FinalRenderModelFlags model_flags = {};
        model_flags.apply_level_of_detail_flags(ModelColorDetail::full);
        create_final_render_objects_from_model(context, style, model, static_cast<CoasterStyleSettings*>(extra), &model_flags, nullptr);
    }
    auto attach_flags = engine::ShaderFlag::instanced;
    attach_model(context, style, model, &attach_flags, level_of_detail, false);
    if (level_of_detail == 0 && builder->mesh != nullptr) {
        auto const secondary_mesh = builder->mesh->create_secondary_mesh(false);
        set_mesh_reference(secondary_mesh.get());
    }
}

namespace {
constexpr auto NEGATIVE_ROUNDING_OFFSET_FLOAT = -0.49999988f;

constexpr auto MINIMUM_LENGTH_FLOAT = 0x1p-22f;

constexpr std::int32_t LATTICE_DIVISOR_COUNT = 5;

constexpr std::uint32_t CUT_PLANAR_FLAGS = profile_ring_flag::PLANAR_HEIGHT | profile_ring_flag::CUT_BY_PLANE;

constexpr std::uint32_t START_CAP_FLAGS = profile_ring_flag::CAP | profile_ring_flag::INVERTED_NORMALS;

constexpr std::uint16_t wooden_material_flags = 4;

constexpr std::uint16_t swapped_axes_material_flags = 8;

constexpr std::uint32_t plate_material_flag = 2;

std::int32_t rounded_lattice_coordinate(float component) {
    auto const scaled = component / static_cast<float>(LATTICE_DIVISOR_COUNT);
    auto const offset = scaled < 0.0f ? NEGATIVE_ROUNDING_OFFSET_FLOAT : 0.5f;
    return static_cast<std::int32_t>(scaled + offset);
}

engine::IntrusivePointer<engine::RefObject> texture_material(PathTable* table, engine::JobState* job_state, MaterialTexturePath& texture,
                                                     CatwalkSupportMaterialLevel material_level, std::uint16_t extra_flags) {
    if (material_level != CatwalkSupportMaterialLevel::far_view && material_level != CatwalkSupportMaterialLevel::near_view) {
        std::uint16_t const material_flags = extra_flags;
        return cached_colored_material(table, job_state, texture.wear_index, texture.adjusted_color, &material_flags);
    }
    std::uint16_t const material_flags = static_cast<std::uint16_t>(extra_flags | (material_level == CatwalkSupportMaterialLevel::near_view ? swapped_axes_material_flags : 0));
    return cached_file_material(table, job_state, nullptr, &texture, &material_flags);
}

engine::IntrusivePointer<engine::RefObject> plate_material(SupportFooterColor const* color) {
    auto* const material = new engine::Material();
    engine::IntrusivePointer<engine::RefObject> holder{material};
    material->color = static_cast<std::uint32_t>(color->color);
    engine::PackedColor packed = {.channels = material->color};
    packed.set_alpha(0xff);
    material->color = packed.channels;
    material->set_specular(0xffb2b2b2, 0x4d);
    {
        engine::FilePath text("base:data/textures/catwalk_textures/catwalk_a_for_modulate.png");
        material->set_texture_moved(text);
    }
    material->flags = material->flags | plate_material_flag;
    return holder;
}

engine::Vector3<float> tilt_after_frame(engine::Matrix4x3rm<float> const& inverse_frame_rotation, engine::Vector3<float> const& direction,
                                      engine::Vector3<float> const& axis, float angle, bool rounded) {
    return tilted_direction(axis_rotation(axis, profile_half_angle(angle, rounded)), inverse_frame_rotation, direction);
}

float tilt_angle(engine::Vector3<float> const& tilt, float x) {
    auto const y_squared = tilt.y * tilt.y;
    auto const z_squared = tilt.z * tilt.z;
    auto const horizontal = y_squared + z_squared;
    return std::atan2(x, std::sqrt(horizontal));
}

float vertical_angle(engine::Vector3<float> const& rotated) {
    auto const x_squared = rotated.x * rotated.x;
    auto const z_squared = rotated.z * rotated.z;
    auto const horizontal = x_squared + z_squared;
    return std::atan2(rotated.y, std::sqrt(horizontal));
}
}

void NLFinalRenderElement::build_catwalk_support_element(engine::JobState* job_state, PathTable* table, CatwalkSupportMaterialLevel material_level,
                                                         bool create_secondary, SupportFooterColor const* color, engine::Vector3<float> const* start,
                                                         engine::Vector3<float> const* end, float start_size, float end_size, float, float start_angle,
                                                         float end_angle, float, float length, bool start_cap, bool end_cap,
                                                         engine::Vector3<float> const* start_axis, bool start_rounded,
                                                         engine::Vector3<float> const* end_axis, bool end_rounded, bool, bool is_type_ten,
                                                         std::int32_t level_of_detail_index, std::int32_t attach_level, bool apply_instancing_flags) {
    auto const wooden_ties_enabled = !is_type_ten && level_of_detail_index < 2;
    auto const average_size = (start_size + end_size) * 0.5f;
    auto const thickness = is_type_ten ? 0.0254f : 0.0381f;
    auto shape = SupportProfileShape::catwalk;
    if (wooden_ties_enabled) {
        auto const larger_size = start_size < end_size ? end_size : start_size;
        if (static_cast<double>(larger_size) > 0.8) {
            shape = larger_size > 1.5f ? SupportProfileShape::catwalk_split_in_thirds : SupportProfileShape::catwalk_split_in_halves;
        }
    }
    CapTemplate cap_template(shape, 0, average_size, thickness, 0.0f, 0.0f);
    auto const texture_scale = is_type_ten ? 20.0f : 0.7f;
    auto const delta_x = end->x - start->x;
    auto const delta_y = end->y - start->y;
    auto const delta_z = end->z - start->z;
    auto const distance = std::sqrt(delta_x * delta_x + delta_y * delta_y + delta_z * delta_z);
    auto direction_x = 0.0f;
    auto direction_z = 0.0f;
    auto length_float = 0.0f;
    if (!(distance < MINIMUM_LENGTH_FLOAT)) {
        auto const inverse_distance = 1.0f / distance;
        direction_x = delta_x * inverse_distance;
        direction_z = delta_z * inverse_distance;
        length_float = distance;
    }
    auto const length_double = static_cast<double>(length_float);
    auto horizontal_length = std::sqrt(direction_z * direction_z + (direction_x * direction_x + 0.0f));
    engine::Vector3<float> horizontal;
    if (horizontal_length < MINIMUM_LENGTH_FLOAT) {
        horizontal_length = 0.0f;
    } else {
        auto const inverse_horizontal = 1.0f / horizontal_length;
        horizontal = {.x = direction_x * inverse_horizontal, .y = 0.0f * inverse_horizontal, .z = direction_z * inverse_horizontal};
    }
    auto const side_count = cap_template.side_count;
    if (length_double < 0.001) {
        return;
    }
    CreationMeshBuilderScope scope;
    auto& builder = scope.builder;
    engine::IntrusivePointer<engine::RefObject> main_material;
    engine::IntrusivePointer<engine::RefObject> cap_material;
    engine::IntrusivePointer<engine::RefObject> wooden_material;
    engine::IntrusivePointer<engine::RefObject> plate;
    engine::Matrix4x3rm<float> frame;
    engine::Vector3<float> local_end;
    beam_frame(*start, *end, false, frame, local_end, 0.0f);
    auto const inverse_frame_rotation = inverse_rotation_without_translation(frame);
    auto start_valid = false;
    auto end_valid = false;
    engine::Vector3<float> start_tilt;
    engine::Vector3<float> end_tilt;
    if (horizontal_length >= MINIMUM_LENGTH_FLOAT) {
        start_valid = !angle_skipped(start_angle);
        if (start_valid) {
            start_tilt = tilt_after_frame(inverse_frame_rotation, horizontal, *start_axis, start_angle, start_rounded);
        }
        if (!angle_skipped(end_angle)) {
            engine::Vector3<float> const reversed = {.x = -horizontal.x, .y = -horizontal.y, .z = -horizontal.z};
            end_tilt = tilt_after_frame(inverse_frame_rotation, reversed, *end_axis, end_angle, end_rounded);
            end_valid = true;
        }
    }
    if (is_type_ten) {
        MaterialTexturePath texture = steel_spine_texture_path(color->wear_type, static_cast<std::uint32_t>(color->color));
        main_material = texture_material(table, job_state, texture, material_level, 0);
        plate = plate_material(color);
    } else {
        MaterialTexturePath texture = wooden_catwalk_texture_path(color->wear_type, static_cast<std::uint32_t>(color->color));
        main_material = texture_material(table, job_state, texture, material_level, 0);
        if (wooden_ties_enabled) {
            MaterialTexturePath tie_texture = wooden_tie_texture_path(color->wear_type, static_cast<std::uint32_t>(color->color));
            wooden_material = texture_material(table, job_state, tie_texture, material_level, wooden_material_flags);
        }
    }
    if ((start_cap || end_cap) && main_material.get() != nullptr) {
        cap_material = engine::IntrusivePointer<engine::RefObject>::retained(main_material.get());
    }
    auto const middle_x = (local_end.x + frame.rows[0][3]) * 0.5f;
    auto const middle_z = (local_end.z + frame.rows[2][3]) * 0.5f;
    auto const noise = engine::value_noise_lattice(rounded_lattice_coordinate(middle_x), 0, rounded_lattice_coordinate(middle_z));
    auto const base_vertex = builder.vertex_count();
    std::uint32_t const profile_flags = is_type_ten ? 0U : profile_ring_flag::SWAPPED_TEXTURE_AXES;
    auto const unit = noise * 0.5f + 0.5f;
    auto const scaled = unit * 4.0f;
    auto const offset = scaled < 0.0f ? NEGATIVE_ROUNDING_OFFSET_FLOAT : 0.5f;
    auto const texture_offset_u = static_cast<float>(static_cast<std::int32_t>(scaled + offset)) * 0.25f + 0.0f;
    auto const texture_offset_v = static_cast<double>(texture_scale * length);
    auto const cut_flags = profile_flags | CUT_PLANAR_FLAGS;
    ProfileRingSetup setup;
    setup.flags = profile_flags;
    setup.plane_normal = {.x = 0, .y = 0, .z = 0};
    setup.texture_height_scale = 0;
    setup.texture_scale.x = texture_scale * ((thickness + start_size) + (thickness + start_size));
    setup.texture_scale.y = 1.0f;
    setup.texture_offset = {.x = texture_offset_u, .y = static_cast<float>(length_double * 0.0 + texture_offset_v)};
    if (start_valid) {
        setup.flags = cut_flags;
        setup.plane_normal = start_tilt;
    }
    engine::Matrix4x3rm<float> ring_frame = frame;
    cap_template.build(start_size, thickness, 0.0f);
    cap_template.add_ring(&builder, setup, ring_frame);
    ring_frame.rows[0][3] = local_end.x;
    ring_frame.rows[1][3] = local_end.y;
    ring_frame.rows[2][3] = local_end.z;
    setup.plane_normal = {.x = 0, .y = 0, .z = 0};
    setup.texture_scale.x = texture_scale * ((thickness + end_size) + (thickness + end_size));
    setup.texture_scale.y = 1.0f;
    setup.texture_offset = {.x = texture_offset_u,
                            .y = static_cast<float>(static_cast<double>(texture_scale) * length_double + texture_offset_v)};
    setup.flags = profile_flags;
    setup.texture_height_scale = 0;
    if (end_valid) {
        setup.flags = cut_flags;
        setup.plane_normal = end_tilt;
    }
    cap_template.build(end_size, thickness, 0.0f);
    cap_template.add_ring(&builder, setup, ring_frame);
    auto const side_total = static_cast<std::uint64_t>(static_cast<std::uint32_t>(side_count));
    auto const add_side_faces = [&](engine::StandardFace& face, std::uint64_t side) {
        auto const first_vertex = cap_template.side_first_vertices[side] + base_vertex;
        auto const circle_vertices = cap_template.circle_vertex_count;
        face.vertices[0] = first_vertex;
        face.vertices[1] = first_vertex + 1;
        face.vertices[2] = first_vertex + 1 + circle_vertices;
        builder.mesh->add_face(face);
        face.vertices[1] = face.vertices[2];
        face.vertices[2] = first_vertex + circle_vertices;
        builder.mesh->add_face(face);
    };
    if (is_type_ten) {
        ScopedMaterialFace scoped;
        for (std::uint64_t side = 0; side != side_total; ++side) {
            auto const main_side = side == 0 || side == side_total / 2;
            scoped.face.material = engine::IntrusivePointer<engine::RefObject>::retained(main_side ? main_material.get() : plate.get());
            add_side_faces(scoped.face, side);
        }
    } else {
        ScopedMaterialFace scoped(main_material.get());
        for (std::uint64_t side = 0; side != side_total; ++side) {
            add_side_faces(scoped.face, side);
        }
    }
    if (cap_material.get() != nullptr) {
        auto const cap_setup = [&](std::uint32_t flags) {
            ProfileRingSetup cap;
            cap.flags = flags;
            cap.plane_normal = {.x = 0, .y = 0, .z = 0};
            cap.texture_height_scale = 0;
            cap.texture_scale = {.x = 1.0f, .y = 1.0f};
            cap.texture_offset = {.x = 0.0f, .y = 0.0f};
            return cap;
        };
        if (start_cap) {
            engine::Matrix4x3rm<float> cap_frame = frame;
            auto cap = cap_setup(START_CAP_FLAGS);
            if (start_valid) {
                cap.flags = START_CAP_FLAGS | CUT_PLANAR_FLAGS;
                cap.plane_normal = start_tilt;
            }
            cap_template.build(start_size, thickness, 0.0f);
            builder.set_default_material(cap_material.get());
            cap_template.add_cap(&builder, cap, cap_frame, false);
            builder.set_default_material(nullptr);
        }
        if (end_cap) {
            engine::Matrix4x3rm<float> cap_frame = frame;
            cap_frame.rows[0][3] = local_end.x;
            cap_frame.rows[1][3] = local_end.y;
            cap_frame.rows[2][3] = local_end.z;
            auto cap = cap_setup(profile_ring_flag::CAP);
            if (end_valid) {
                cap.flags = profile_ring_flag::CAP | CUT_PLANAR_FLAGS;
                cap.plane_normal = end_tilt;
            }
            cap_template.build(end_size, thickness, 0.0f);
            builder.set_default_material(cap_material.get());
            cap_template.add_cap(&builder, cap, cap_frame, true);
            builder.set_default_material(nullptr);
        }
    }
    if (wooden_ties_enabled && builder.mesh != nullptr && wooden_material.get() != nullptr) {
        auto start_rungs_frame = frame;
        auto end_rungs_frame = frame;
        end_rungs_frame.rows[0][3] = local_end.x;
        end_rungs_frame.rows[1][3] = local_end.y;
        end_rungs_frame.rows[2][3] = local_end.z;
        if (start_valid) {
            start_rungs_frame.rotate_locally_around_y(-tilt_angle(start_tilt, start_tilt.x));
        }
        if (end_valid) {
            end_rungs_frame.rotate_locally_around_y(-tilt_angle(end_tilt, -end_tilt.x));
        }
        engine::Vector3<float> const forward = {.x = 1.0f, .y = 0.0f, .z = 0.0f};
        start_rungs_frame.rotate_locally_around_z(-vertical_angle(start_rungs_frame.rotate_vector(forward)));
        end_rungs_frame.rotate_locally_around_z(-vertical_angle(end_rungs_frame.rotate_vector(forward)));
        constexpr auto RUNG_HALF_WIDTH_RATIO = 0.45f;
        constexpr auto RUNG_HALF_DEPTH = 0.01905f;
        engine::Vector3<float> const rung_span = {
            .x = end_rungs_frame.rows[0][3] - start_rungs_frame.rows[0][3],
            .y = end_rungs_frame.rows[1][3] - start_rungs_frame.rows[1][3],
            .z = end_rungs_frame.rows[2][3] - start_rungs_frame.rows[2][3],
        };
        auto const rung_estimate = engine::length(rung_span) / 0.2f;
        auto const rung_rounding = !(rung_estimate >= 0) ? -0.49999988f : 0.5f;
        auto const rung_count = static_cast<std::int32_t>(rung_estimate + rung_rounding);
        auto const alternate_rungs = level_of_detail_index != 0;
        for (auto rung = 0; rung < rung_count; ++rung) {
            if (alternate_rungs && (rung & 1) != 0) {
                continue;
            }
            auto const fraction = (static_cast<float>(rung) + 0.5f) / static_cast<float>(rung_count);
            engine::Matrix4x3rm<float> rung_frame;
            engine::GraphTools::slerp_frames(rung_frame, start_rungs_frame, end_rungs_frame, fraction);
            builder.push_matrix();
            builder.multiply(rung_frame);
            auto const rung_width = start_size * (1.0f - fraction) + fraction * end_size;
            builder.add_textured_box(wooden_material.get(), alternate_rungs, rung_width * -RUNG_HALF_WIDTH_RATIO, rung_width * RUNG_HALF_WIDTH_RATIO, 0, 0.05715f,
                                     -RUNG_HALF_DEPTH, RUNG_HALF_DEPTH);
            builder.pop_matrix();
        }
    }
    {
        auto* const model = new engine::Model();
        engine::IntrusivePointer<engine::Model> model_holder{model};
        model->add_mesh(builder.mesh.get());
        if (main_material.get() != nullptr) {
            model->add_material(main_material.get(), true);
        }
        if (cap_material.get() != nullptr) {
            model->add_material(cap_material.get(), true);
        }
        if (plate.get() != nullptr) {
            model->add_material(plate.get(), true);
        }
        model->update_material_list();
        engine::ShaderFlag attach_flags{};
        attach_model(job_state, table, model, &attach_flags, attach_level, apply_instancing_flags);
    }
    if (builder.mesh != nullptr && create_secondary) {
        auto const secondary_mesh = builder.mesh->create_secondary_mesh(false);
        set_mesh_reference(secondary_mesh.get());
    }
}

namespace {
constexpr std::int32_t FLUSH_VERTEX_CARRY = 0x18;

constexpr std::size_t FLUSH_RECORD_LIMIT = 0x1f3;

constexpr std::int32_t CAP_POINT_COUNT = 16;

constexpr auto CAP_ANGLE_STEP = 0.0625;

constexpr auto SEGMENT_SPACING = 0.35f;

struct ChainRingPoint {
    engine::Matrix4x3rm<float> frame = engine::Matrix4x3rm<float>::identity();
    std::uint32_t tie_color = 0xff000000U;
    std::uint32_t color = 0xffffffffU;
    std::uint8_t first_of_strip = 0;
    std::uint8_t overridden = 0;
    std::uint8_t backward = 0;
};
}

void NLFinalRenderElement::build_chain_element(engine::JobState* context, PathTable* table, NLCoaster* coaster, Track const* track,
                                               NLSection const* section, std::uint32_t, ChainParameters const* chain_parameters,
                                               bool apply_instancing_flags) {
    CoasterStyleSettings settings;
    ScopedCreationMeshBuilder scoped_builder;
    auto* const builder = scoped_builder.builder;
    engine::IntrusivePointer<engine::Material> strip_material;
    engine::IntrusivePointer<engine::RefObject> second_material;
    engine::IntrusivePointer<engine::RefObject> first_material;
    std::vector<Segment*> segments;
    auto const track_length = track->trace_length(TrackTrace::center);
    auto const gear_diameter = chain_parameters->gear_diameter;
    auto const profile_width = std::max(static_cast<float>(chain_parameters->chain_width), 0x1.999998p-6f);
    auto const cover_width = chain_parameters->chain_relative_cover_width;
    auto const chain_x = chain_parameters->chain_x;
    auto const chain_y = chain_parameters->chain_y;
    auto const offset_x_source = !chain_parameters->inverted ? chain_x : -chain_x;
    auto const offset_y_source = !chain_parameters->inverted ?chain_y : -chain_y;
    bool uses_plain_autometal = false;
    if (coaster->style_settings.no_paint) {
        uses_plain_autometal = coaster->style->track_style->core.no_paint_metal;
    }
    auto* const segmentation = track->segmentation();
    segmentation->collect_section_segments(section, segments);
    if (!segments.empty()) {
        auto* const first_segment = segments.front();
        auto* const last_segment = segments.back();
        std::vector<ChainRingPoint> points;
        settings.assign(coaster->style_settings);
        first_segment->settings.apply_overrides(&settings);
        auto const radius = static_cast<float>(gear_diameter * 0.5);
        auto const cover = static_cast<float>(cover_width);
        auto const offset_x = static_cast<float>(offset_x_source);
        auto const offset_y = static_cast<float>(offset_y_source);
        auto const negative_radius = -radius;
        auto const segment_total = segments.size();
        auto const segment_loop_count = segment_total > 1 ? segment_total : 1;
        auto const frame_at = [&](double position) {
            engine::Matrix4x3rm<float> frame;
            track->single_precision_frame_at_distance(TrackTrace::center, position, true, frame);
            if (chain_parameters->inverted) {
                frame.rotate_locally_around_z(engine::radians(180.0f));
            }
            frame.translate_locally(offset_x, offset_y, 0.0f);
            return frame;
        };
        auto const append_point = [&](engine::Matrix4x3rm<float> const& frame, std::uint8_t first_of_strip, SegmentSettings const& segment_settings,
                                      double position, std::uint8_t backward) {
            points.resize(points.size() + 1);
            auto& point = points.back();
            point.first_of_strip = first_of_strip;
            point.frame = frame;
            point.overridden = segment_settings.has_tunnel();
            point.tie_color = settings.tie_color;
            point.color = sky_light_color(track->sky_light_factor_at(TrackTrace::center, position));
            point.backward = backward;
        };
        for (std::int32_t index = 0; index != CAP_POINT_COUNT + 1; ++index) {
            auto const position = section->start_distance(TrackTrace::center);
            auto frame = frame_at(position);
            if (static_cast<std::uint32_t>(index) <= 0xf) {
                frame.translate_locally(0.0f, negative_radius, 0.0f);
                frame.rotate_locally_around_x(static_cast<float>(static_cast<double>(CAP_POINT_COUNT - index) * CAP_ANGLE_STEP * engine::radians(180.0)));
                frame.translate_locally(0.0f, radius, 0.0f);
            }
            append_point(frame, index == 0, first_segment->settings, position, 0);
        }
        for (std::size_t segment_index = 0; segment_index != segment_loop_count; ++segment_index) {
            auto* const segment = segments[segment_index];
            settings.assign(coaster->style_settings);
            segment->settings.apply_overrides(&settings);
            auto const start = segment->start_distance(TrackTrace::center);
            auto const end = segment->end_distance(TrackTrace::center);
            auto const length = segment->length(TrackTrace::center);
            auto const count = segment_count(SegmentRounding::nearest, length, SEGMENT_SPACING);
            if (count < 0) {
                continue;
            }
            for (std::int32_t index = 0;; ++index) {
                auto const position = segment_boundary_position(index, count, track_length, length, start, end);
                auto const frame = frame_at(position);
                append_point(frame, index == 0, segment->settings, position, 0);
                if (index == count) {
                    break;
                }
            }
        }
        settings.assign(coaster->style_settings);
        last_segment->settings.apply_overrides(&settings);
        {
            auto const position = section->end_distance(TrackTrace::center);
            auto const frame = frame_at(position);
            append_point(frame, 1, last_segment->settings, position, 0);
        }
        for (std::int32_t index = 1; index != CAP_POINT_COUNT + 1; ++index) {
            auto const position = section->end_distance(TrackTrace::center);
            auto frame = frame_at(position);
            frame.translate_locally(0.0f, negative_radius, 0.0f);
            frame.rotate_locally_around_x(static_cast<float>(static_cast<double>(index) * CAP_ANGLE_STEP * -engine::radians(180.0)));
            frame.translate_locally(0.0f, radius, 0.0f);
            append_point(frame, 0, last_segment->settings, position, 0);
        }
        auto const diameter = radius + radius;
        for (std::size_t reverse_index = 0; reverse_index != segment_loop_count; ++reverse_index) {
            auto* const segment = segments[segment_total - 1 - reverse_index];
            settings.assign(coaster->style_settings);
            segment->settings.apply_overrides(&settings);
            auto const start = segment->start_distance(TrackTrace::center);
            auto const end = segment->end_distance(TrackTrace::center);
            auto const length = segment->length(TrackTrace::center);
            auto const count = segment_count(SegmentRounding::nearest, length, SEGMENT_SPACING);
            if (count < 0) {
                continue;
            }
            for (std::int32_t index = 0;; ++index) {
                auto const position = segment_boundary_position(count - index, count, track_length, length, start, end);
                auto frame = frame_at(position);
                frame.rotate_locally_around_x(engine::radians(180.0f));
                frame.translate_locally(0.0f, diameter, 0.0f);
                append_point(frame, index == 0, segment->settings, position, 1);
                if (index == count) {
                    break;
                }
            }
        }
        if (!points.empty()) {
            auto const point_loop_count = points.size() > 1 ? points.size() : 1;
            auto const half_width = profile_width * 0.5f;
            auto const slot_half_width = half_width - 0.005f;
            auto const slot_height = slot_half_width;
            auto const slot_floor = 0.005f;
            auto const cover_half_width = profile_width * ((1.0f - cover) * 0.5f);
            auto const negative_half_width = -half_width;
            auto const negative_cover_half_width = -cover_half_width;
            auto const negative_slot_half_width = -slot_half_width;
            std::uint32_t previous_tie_color = 0xff000000U;
            std::uint32_t previous_overridden = 0;
            std::size_t record_counter = 0;
            auto const refresh_first_material = [&](ChainRingPoint const& point, std::uint32_t overridden_state) {
                if (first_material.get() != nullptr && point.overridden == overridden_state) {
                    return;
                }
                std::uint16_t const options = point.overridden;
                first_material = cached_autometal_color_material(table, context, 0xff3f3f3fU, &options);
            };
            for (std::size_t index = 0; index != point_loop_count; ++index) {
                auto& point = points[index];
                if (point.backward != 0) {
                    continue;
                }
                auto const overridden_state = previous_overridden & 1U;
                refresh_first_material(point, overridden_state);
                auto const reuse_second = second_material.get() != nullptr && point.overridden == overridden_state;
                if (!uses_plain_autometal) {
                    if (!(reuse_second && point.tie_color == previous_tie_color)) {
                        std::uint16_t const options = point.overridden;
                        second_material = cached_autometal_color_material(table, context, point.tie_color, &options);
                    }
                } else if (!reuse_second) {
                    std::uint16_t const options = point.overridden;
                    second_material = cached_autometal_material(table, context, &options);
                }
                previous_tie_color = point.tie_color;
                previous_overridden = point.overridden != 0;
                std::array<engine::Vector3<float>, 12> outline = {{
                    {.x = negative_half_width, .y = half_width, .z = 0.0f},
                    {.x = negative_cover_half_width, .y = half_width, .z = 0.0f},
                    {.x = negative_cover_half_width, .y = slot_height, .z = 0.0f},
                    {.x = negative_slot_half_width, .y = slot_height, .z = 0.0f},
                    {.x = negative_slot_half_width, .y = slot_floor, .z = 0.0f},
                    {.x = slot_half_width, .y = slot_floor, .z = 0.0f},
                    {.x = slot_half_width, .y = slot_height, .z = 0.0f},
                    {.x = cover_half_width, .y = slot_height, .z = 0.0f},
                    {.x = cover_half_width, .y = half_width, .z = 0.0f},
                    {.x = half_width, .y = half_width, .z = 0.0f},
                    {.x = half_width, .y = 0.0f, .z = 0.0f},
                    {.x = negative_half_width, .y = 0.0f, .z = 0.0f},
                }};
                for (auto& outline_point : outline) {
                    outline_point = transformed_point(point.frame, outline_point);
                }
                std::array<engine::Vector3<float>, 4> normals = {{
                    {.x = 0.0f, .y = 1.0f, .z = 0.0f},
                    {.x = 1.0f, .y = 0.0f, .z = 0.0f},
                    {.x = 0.0f, .y = -1.0f, .z = 0.0f},
                    {.x = -1.0f, .y = 0.0f, .z = 0.0f},
                }};
                for (auto& normal : normals) {
                    normal = point.frame.rotate_vector(normal);
                }
                if (record_counter > FLUSH_RECORD_LIMIT) {
                    builder->start_continuation_mesh(index == 0 ? 0 : FLUSH_VERTEX_CARRY);
                    record_counter = 0;
                }
                auto const first_vertex = builder->vertex_count();
                builder->color = point.color;
                constexpr std::array<std::array<std::size_t, 3>, 12> SIDES = {{
                    {0, 0, 1},
                    {1, 1, 2},
                    {2, 2, 3},
                    {1, 3, 4},
                    {0, 4, 5},
                    {3, 5, 6},
                    {2, 6, 7},
                    {3, 7, 8},
                    {0, 8, 9},
                    {1, 9, 10},
                    {2, 10, 11},
                    {3, 11, 0},
                }};
                for (auto const& side : SIDES) {
                    builder->normal = normals[side[0]];
                    builder->add_vertex(outline[side[1]]);
                    builder->add_vertex(outline[side[2]]);
                }
                if (point.first_of_strip == 0) {
                    for (std::int32_t side_index = 0; side_index != 12; ++side_index) {
                        auto* const material = side_index < 2 || side_index > 6 ? second_material.get() : first_material.get();
                        builder->mesh->set_face_list_depth(static_cast<std::size_t>(side_index + 1));
                        builder->add_quad(first_vertex - 24 + 2 * side_index, first_vertex - 23 + 2 * side_index, first_vertex + 1 + 2 * side_index,
                                          first_vertex + 2 * side_index, material);
                    }
                    builder->mesh->set_face_list_depth(0);
                }
                ++record_counter;
            }
            record_counter = 0;
            for (std::size_t index = 0; index != point_loop_count;) {
                auto& point = points[index];
                if (point.backward == 0) {
                    ++index;
                    continue;
                }
                auto overridden_state = previous_overridden & 1U;
                refresh_first_material(point, overridden_state);
                if (!(second_material.get() != nullptr && point.overridden == overridden_state && point.tie_color == previous_tie_color)) {
                    std::uint16_t const options = point.overridden;
                    second_material = cached_autometal_color_material(table, context, point.tie_color, &options);
                    previous_tie_color = point.tie_color;
                    overridden_state = point.overridden;
                }
                previous_overridden = overridden_state != 0;
                std::array<engine::Vector3<float>, 8> outline = {{
                    {.x = negative_half_width, .y = half_width, .z = 0.0f},
                    {.x = half_width, .y = half_width, .z = 0.0f},
                    {.x = half_width, .y = 0.0f, .z = 0.0f},
                    {.x = negative_half_width, .y = 0.0f, .z = 0.0f},
                    {.x = negative_slot_half_width, .y = slot_height, .z = 0.0f},
                    {.x = slot_half_width, .y = slot_height, .z = 0.0f},
                    {.x = slot_half_width, .y = slot_floor, .z = 0.0f},
                    {.x = negative_slot_half_width, .y = slot_floor, .z = 0.0f},
                }};
                for (auto& outline_point : outline) {
                    outline_point = transformed_point(point.frame, outline_point);
                }
                std::array<engine::Vector3<float>, 6> normals = {{
                    {.x = 0.0f, .y = 1.0f, .z = 0.0f},
                    {.x = 1.0f, .y = 0.0f, .z = 0.0f},
                    {.x = 0.0f, .y = -1.0f, .z = 0.0f},
                    {.x = -1.0f, .y = 0.0f, .z = 0.0f},
                    {.x = 0.0f, .y = 0.0f, .z = 1.0f},
                    {.x = 0.0f, .y = 0.0f, .z = -1.0f},
                }};
                for (auto& normal : normals) {
                    normal = point.frame.rotate_vector(normal);
                }
                if (record_counter > FLUSH_RECORD_LIMIT) {
                    builder->start_continuation_mesh(index == 0 ? 0 : FLUSH_VERTEX_CARRY);
                    record_counter = 0;
                }
                auto const first_vertex = builder->vertex_count();
                builder->color = point.color;
                builder->normal = normals[0];
                builder->add_vertex(outline[0]);
                builder->add_vertex(outline[1]);
                builder->normal = normals[1];
                builder->add_vertex(outline[1]);
                builder->add_vertex(outline[2]);
                builder->normal = normals[2];
                builder->add_vertex(outline[2]);
                builder->add_vertex(outline[3]);
                builder->normal = normals[3];
                builder->add_vertex(outline[3]);
                builder->add_vertex(outline[0]);
                builder->normal = normals[0];
                builder->add_vertex(outline[7]);
                builder->add_vertex(outline[6]);
                builder->normal = normals[1];
                builder->add_vertex(outline[4]);
                builder->add_vertex(outline[7]);
                builder->normal = normals[2];
                builder->add_vertex(outline[6]);
                builder->add_vertex(outline[5]);
                builder->normal = normals[3];
                builder->add_vertex(outline[5]);
                builder->add_vertex(outline[4]);
                builder->normal = normals[5];
                builder->add_vertex(outline[1]);
                builder->add_vertex(outline[5]);
                builder->add_vertex(outline[4]);
                builder->add_vertex(outline[0]);
                builder->normal = normals[4];
                builder->add_vertex(outline[0]);
                builder->add_vertex(outline[4]);
                builder->add_vertex(outline[5]);
                builder->add_vertex(outline[1]);
                auto emits_end_part = point.first_of_strip != 0;
                if (!emits_end_part) {
                    builder->mesh->set_face_list_depth(1);
                    builder->set_default_material(second_material.get());
                    for (std::int32_t side_index = 0; side_index != 8; ++side_index) {
                        if (side_index != 0) {
                            builder->mesh->set_face_list_depth(static_cast<std::size_t>(side_index + 1));
                        }
                        if (side_index == 4) {
                            builder->set_default_material(first_material.get());
                        }
                        builder->add_quad(first_vertex - 24 + 2 * side_index, first_vertex - 23 + 2 * side_index, first_vertex + 1 + 2 * side_index,
                                          first_vertex + 2 * side_index, nullptr);
                    }
                    builder->mesh->set_face_list_depth(0);
                    emits_end_part = point.first_of_strip != 0;
                }
                if (emits_end_part) {
                    builder->mesh->set_face_list_depth(9);
                    builder->add_quad(first_vertex + 20, first_vertex + 21, first_vertex + 22, first_vertex + 23, second_material.get());
                    builder->mesh->set_face_list_depth(0);
                }
                ++index;
                if (index == points.size() || points[index].first_of_strip != 0) {
                    builder->mesh->set_face_list_depth(10);
                    builder->add_quad(first_vertex + 16, first_vertex + 17, first_vertex + 18, first_vertex + 19, second_material.get());
                    builder->mesh->set_face_list_depth(0);
                }
                ++record_counter;
            }
        }
        {
            auto* const mesh = builder->mesh.get();
            mesh->merge_face_lists();
            mesh->remove_unreferenced_vertices();
            if (engine::EngineInitParameters::instance().vertex_cache_size >= 1) {
                mesh->reorder_vertices_by_first_use();
            }
            apply_box_texture_mapping(static_cast<engine::MeshBase*>(mesh), {});
            builder->merge_compatible_meshes();
        }
        if (!points.empty()) {
            auto const strip_thickness = static_cast<float>(static_cast<double>(profile_width) * 0.28);
            engine::Vector3<float> previous_middle = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
            double accumulated_length = 0.0;
            std::uint32_t previous_overridden = 0;
            for (std::size_t index = 0; index < points.size(); ++index) {
                auto& point = points[index];
                auto const current_width = chain_parameters->chain_width;
                engine::Vector3<float> left = {.x = static_cast<float>(current_width * -0.375), .y = strip_thickness, .z = 0.0f};
                engine::Vector3<float> right = {.x = static_cast<float>(current_width * 0.375), .y = strip_thickness, .z = 0.0f};
                engine::Vector3<float> strip_normal = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
                auto const floored_length = std::floor(accumulated_length);
                auto const length_carry = point.first_of_strip == 0 ? 0.0 : floored_length;
                if (!(index != 0 && point.overridden == (previous_overridden & 1U))) {
                    strip_material.reset();
                    strip_material = engine::Material::create();
                    engine::FilePath path;
                    {
                        engine::FilePath decoded_path("base:data/coaster/chain/chain.nl2mat");
                        path.assign_moved(decoded_path);
                    }
                    auto const program = load_shader_program(context, path, false);
                    if (program != nullptr) {
                        strip_material->set_shader_program(program);
                    }
                    if (point.overridden != 0) {
                        mark_material_unlit(strip_material.get());
                    }
                    previous_overridden = point.overridden != 0;
                }
                left = transformed_point(point.frame, left);
                right = transformed_point(point.frame, right);
                strip_normal = point.frame.rotate_vector(strip_normal);
                accumulated_length = accumulated_length - length_carry;
                auto const sum_x = left.x + right.x;
                auto const sum_y = left.y + right.y;
                auto const sum_z = left.z + right.z;
                engine::Vector3<float> const middle = {.x = sum_x * 0.5f, .y = sum_y * 0.5f, .z = sum_z * 0.5f};
                if (point.first_of_strip == 0) {
                    auto const delta_x = previous_middle.x - middle.x;
                    auto const delta_y = previous_middle.y - middle.y;
                    auto const delta_z = previous_middle.z - middle.z;
                    auto const squared_y = delta_y * delta_y;
                    auto const partial_sum = delta_x * delta_x + squared_y;
                    auto const squared_length = delta_z * delta_z + partial_sum;
                    auto const distance = std::sqrt(squared_length);
                    accumulated_length = accumulated_length + static_cast<double>(distance) * -0.84 / (chain_parameters->chain_width * 0.75);
                }
                auto const first_vertex = builder->vertex_count();
                builder->color = point.color;
                builder->normal = strip_normal;
                auto const texture_u = static_cast<float>(accumulated_length);
                builder->texture_coordinate = {.x = texture_u, .y = 0.0f};
                builder->add_vertex(left);
                builder->texture_coordinate = {.x = texture_u, .y = 1.0f};
                builder->add_vertex(right);
                if (point.first_of_strip == 0) {
                    builder->add_quad(first_vertex - 2, first_vertex - 1, first_vertex + 1, first_vertex, strip_material.get());
                }
                previous_middle = middle;
            }
        }
    }
    auto* const model = new engine::Model();
    engine::IntrusivePointer<engine::Model> model_holder{model};
    model->add_mesh(builder->mesh.get());
    model->update_material_list();
    FinalRenderModelFlags model_flags = {};
    model_flags.apply_level_of_detail_flags(ModelColorDetail::full);
    create_final_render_objects_from_model(context, table, model, &settings, &model_flags,
                                           nullptr);
    engine::ShaderFlag attach_flags{};
    attach_model(context, table, model, &attach_flags, 0, apply_instancing_flags);
    auto const secondary_mesh = builder->mesh->create_secondary_mesh(false);
    set_mesh_reference(secondary_mesh.get());
}

namespace {
constexpr auto static_object_flags = engine::ShaderFlag::no_motion_stencil | engine::ShaderFlag::static_object;

constexpr std::int32_t NO_BONE_LIMIT = 0;
}

void NLFinalRenderElement::attach_model(engine::JobState* job, PathTable* table, engine::Model* model, engine::ShaderFlag* flags, std::int32_t level,
                                        bool static_object) {
    if (static_object) {
        auto const previous_flags = *flags;
        *flags = previous_flags | static_object_flags;
        if (has_flag(previous_flags, engine::ShaderFlag::instanced)) {
            engine::log_warning("Static object and GPU instancing requested\n");
        }
    }
    std::map<engine::IntrusivePointer<engine::RefObject>, std::shared_ptr<engine::Shader>, engine::AddressOrder<engine::RefObject>> material_shaders;
    std::vector<std::shared_ptr<engine::Shader>> shaders;
    std::vector<std::int32_t> indices;
    engine::IntrusivePointer<engine::RefObject> material;
    std::map<std::int32_t, std::int32_t> vertex_remap;

    auto const material_total = static_cast<std::int32_t>(model->material_count());
    shaders.reserve(static_cast<std::size_t>(static_cast<std::int64_t>(material_total)));
    for (std::int32_t material_index = 0; material_index < material_total; ++material_index) {
        material = model->material_reference(material_index);
        auto* const key = material.get();
        if (material_shaders.contains(key)) {
            continue;
        }
        auto const lookup_flags = *flags;
        auto shader = table->find_shader(key, lookup_flags);
        if (shader.get() == nullptr) {
            {
                engine::FilePath directory;
                auto creation_flags = *flags;
                auto created = engine::create_material_shader(*job, static_cast<engine::Material*>(key), directory, nullptr, &creation_flags,
                                                            NO_BONE_LIMIT);
                shader = std::move(created);
            }
            auto const insertion_flags = *flags;
            table->insert_shader(key, insertion_flags, shader);
        }
        material_shaders.try_emplace(engine::IntrusivePointer<engine::RefObject>::retained(key), shader);
        auto const known = std::any_of(shaders.begin(), shaders.end(), [&](auto const& candidate) { return candidate.get() == shader.get(); });
        if (!known) {
            shaders.push_back(shader);
        }
    }

    for (auto const& shader : shaders) {
        vertex_remap.clear();
        indices.clear();
        if (shader.get() == nullptr) {
            continue;
        }
        auto const mesh_total = static_cast<std::int32_t>(model->mesh_count());
        for (std::int32_t mesh_index = 0; mesh_index < mesh_total; ++mesh_index) {
            auto const mesh = model->mesh_reference(mesh_index);
            auto* const container = mesh->node_container();
            auto const triangle_total = static_cast<std::int32_t>(container->triangle_count());
            auto const required_indices = static_cast<std::size_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(static_cast<std::uint32_t>(triangle_total) * 3u)));
            indices.reserve(required_indices);
            for (std::int32_t triangle_index = 0; triangle_index < triangle_total; ++triangle_index) {
                std::array<std::int32_t, 3> vertices;
                auto* const part = mesh->node_container();
                part->triangle(triangle_index, vertices, &material);
                auto* const triangle_material = material.get();
                auto belongs_to_shader = false;
                if (triangle_material != nullptr && !material_shaders.empty()) {
                    auto const found = material_shaders.find(triangle_material);
                    belongs_to_shader = found != material_shaders.end() && found->second.get() == shader.get();
                }
                if (belongs_to_shader) {
                    for (auto const vertex : vertices) {
                        auto const existing = vertex_remap.find(vertex);
                        if (existing != vertex_remap.end()) {
                            indices.push_back(existing->second);
                            continue;
                        }
                        auto const remapped = static_cast<std::int32_t>(vertex_remap.size());
                        vertex_remap.emplace(vertex, remapped);
                        indices.push_back(remapped);
                    }
                }
                if (indices.size() != UINT16_MAX) {
                    continue;
                }
                build_mesh_batch(mesh.get(), shader, vertex_remap, indices, level);
                vertex_remap.clear();
                indices.clear();
            }
            if (indices.empty()) {
                continue;
            }
            build_mesh_batch(mesh.get(), shader, vertex_remap, indices, level);
            vertex_remap.clear();
            indices.clear();
        }
    }
}

namespace {
constexpr std::size_t VERTEX_LIMIT = 0x10000;

constexpr std::uint32_t VERTEX_COUNT_MASK = 0xffff;
}

void NLFinalRenderElement::build_mesh_batch(engine::MeshBase* mesh, std::shared_ptr<engine::Shader> shader,
                                            std::map<std::int32_t, std::int32_t>& vertex_remap, std::vector<std::int32_t>& indices,
                                            std::int32_t level)
{
    ASSERT(shader.get() != nullptr);
    if (vertex_remap.size() >= VERTEX_LIMIT) {
        engine::Tools::intern_error("Too many vertices");
    }
    engine::RendererContextAcquisition const acquisition(engine::Renderer::instance());
    auto const vertex_total = static_cast<std::uint32_t>(vertex_remap.size());
    auto const pool_selector = static_cast<std::uint32_t>(level) + 1;
    auto const vertex_count = static_cast<std::int32_t>(vertex_total & VERTEX_COUNT_MASK);
    auto vertex_buffer = engine::create_pooled_vertex_buffer(std::shared_ptr<engine::Shader>(shader),
                                                           static_cast<std::uint16_t>(vertex_total & VERTEX_COUNT_MASK), pool_selector);
    ASSERT(vertex_buffer != nullptr);
    std::int32_t first_vertex = 0;
    auto writer = vertex_buffer->allocate_vertices(acquisition.lock.context, vertex_count, &first_vertex);
    {
        engine::VertexConversionScratch scratch;
        for (auto const& [source_index, destination_offset] : vertex_remap) {
            shader->setup.vertex_elements.write_vertex_attributes(mesh, &scratch, &writer, source_index,
                                          first_vertex + destination_offset, nullptr, nullptr, nullptr, 0);
        }
    }
    vertex_buffer->commit_vertices(acquisition.lock.context, &writer);
    if (indices.size() >= INT32_MAX) {
        engine::Tools::intern_error("Too many indices");
    }
    auto const index_count = indices.size();
    auto index_buffer = engine::create_pooled_index_buffer(std::shared_ptr<engine::Shader>(shader), static_cast<std::int32_t>(index_count), pool_selector);
    ASSERT(index_buffer != nullptr);
    index_buffer->lock();
    auto const first_index = index_buffer->allocate_indices(static_cast<std::int32_t>(index_count));
    auto* const destination = index_buffer->indices.data() + first_index;
    for (std::uint64_t position = 0; position < index_count; ++position) {
        destination[position] = static_cast<std::uint16_t>(static_cast<std::uint32_t>(first_vertex) + indices.data()[position]);
    }
    index_buffer->unlock();
    auto* const shader_pointer = shader.get();
    if (render_list_node.entry == nullptr) {
        render_list_node.assign_layout(vertex_buffer, shader_pointer);
        render_list_node.set_triangle_range(index_buffer.get(), first_index, static_cast<std::int32_t>(index_count));
    } else {
        auto* const created = new engine::RenderListNode(vertex_buffer, shader_pointer);
        created->set_triangle_range(index_buffer.get(), first_index, static_cast<std::int32_t>(index_count));
        auto* tail = &render_list_node;
        while (tail->next != nullptr) {
            tail = tail->next;
        }
        tail->next = created;
    }
    auto node = std::make_unique<engine::RenderObjectBufferNode>(vertex_buffer, first_vertex, vertex_count, index_buffer, first_index,
                                                               static_cast<std::int32_t>(index_count));
    node->next = std::move(buffer_nodes);
    buffer_nodes = std::move(node);
}

void NLFinalRenderElement::attach_mesh_with_materials(engine::JobState* job, PathTable* table, engine::MeshBase* mesh, std::int32_t material_count,
                                                      engine::RefObject* const* materials, engine::ShaderFlag const* flags, std::int32_t level,
                                                      bool static_object) {
    auto* const model = new engine::Model();
    engine::IntrusivePointer<engine::Model> model_holder{model};
    for (std::int32_t index = 0; index < material_count; ++index) {
        model->add_material(materials[index], true);
    }
    model->add_mesh(mesh);
    auto attach_flags = *flags;
    attach_model(job, table, model, &attach_flags, level, static_object);
}

void NLFinalRenderElement::submit_render_list(engine::ViewState const& view) const {
    for (auto const* node = &render_list_node; node != nullptr; node = node->next) {
        if ((node->enabled_stages & view.stage_mask) == 0) {
            continue;
        }
        engine::submit_index_slice(node->entry.get(),&node->triangle_indices, nullptr, 0);
    }
}

void NLFinalRenderElement::render_static(engine::GameObject* object, engine::ViewState const& view) const {
    engine::set_current_render_object(object);
    submit_render_list(view);
    engine::current_render_objects[1] = nullptr;
}

void NLFinalRenderElement::render_moveable(engine::GameObject* object, engine::ViewState const& view) const {
    auto& states = engine::current_render_objects;
    states[0] = object;
    states[1] = object;
    submit_render_list(view);
    engine::finish_object_render();
}

namespace {
constexpr std::int32_t unpainted_connector_type = 0x21;

constexpr std::int32_t painted_connector_type = 1;
}

void NLFinalRenderElement::build_rail_support_connector_element(engine::JobState* context, PathTable* table, NLCoaster* coaster,
                                                                ModelColorDetail detail, CoasterStyleSettings* style,
                                                                RailConnectorPlacement* placement, SupportNodeMainBeam* main_beam,
                                                                float sky_light_factor, bool near_detail, bool with_secondary_mesh, bool,
                                                                std::int32_t simplified, bool apply_instancing_flags, bool unpainted_metal) {
    CreationMeshBuilderScope scope;
    auto* const builder = &scope.builder;
    if (static_cast<bool>(placement->callback())) {
        std::uint16_t material_flags = 0;
        auto support_material =
            table->cached_named_material(unpainted_metal ? "AUTONOPAINTMETAL" : "AUTOSUPPORT", &material_flags);
        material_flags = 0;
        auto tie_material = table->cached_named_material("AUTOTIE", &material_flags);
        auto const track_index = static_cast<std::size_t>(static_cast<std::int64_t>(placement->track_index));
        ASSERT_VECTOR_INDEX(track_index, coaster->tracks.size());
        auto* const track_host = coaster->tracks.data() +track_index;
        GameObjectRegistrationTarget target = {.track_host = track_host};
        auto const connector_type = unpainted_metal ? unpainted_connector_type : painted_connector_type;
        FinalRenderCreateRascInput input;
        input.target = &target;
        input.builder = builder;
        input.table = table;
        input.placement = placement;
        engine::convert<float, double>(placement->track_frame, input.track_frame);
        engine::convert<float, double>(placement->connector_frame, input.connector_frame);
        input.track_host = track_host;
        input.main_beam = main_beam;
        input.support_material = support_material;
        input.tie_material = tie_material;
        input.coaster_style_settings = &coaster->style_settings;
        input.type = connector_type;
        input.sky_light_factor = sky_light_factor;
        input.near_detail = near_detail;
        input.unpainted_metal = unpainted_metal;
        placement->callback()(*context, input);
    }
    auto* const model = new engine::Model();
    engine::IntrusivePointer<engine::Model> model_holder{model};
    model->add_mesh(builder->mesh.get());
    model->update_material_list();
    FinalRenderModelFlags model_flags = {};
    model_flags.apply_level_of_detail_flags(detail);
    create_final_render_objects_from_model(context, table, model, style, &model_flags, nullptr);
    engine::ShaderFlag attach_flags{};
    attach_model(context, table, model, &attach_flags, simplified, apply_instancing_flags);
    if (builder->mesh != nullptr && with_secondary_mesh) {
        auto const secondary_mesh = builder->mesh->create_secondary_mesh(false);
        set_mesh_reference(secondary_mesh.get());
    }
}

namespace {
constexpr std::uint32_t box_mapping_flag = 0x200;

constexpr auto FIRST_TEXTURE_SCALE = 0.7f;

constexpr auto SECOND_TEXTURE_SCALE = 0.2f;

constexpr auto WALL_TEXTURE_SCALE = 0.2f;

constexpr auto PANEL_REAR_LIMIT = -0.66f;

constexpr auto PANEL_FRONT_LIMIT = 0.66f;

struct Emitter {
    CreationMeshBuilder* builder;
    engine::Matrix4x3rm<float> const* frame;

    engine::Vector3<float> local(engine::Vector3<float> const& point) const {
        auto inverse = *frame;
        inverse.invert_rigid();
        return transformed_point(inverse, point);
    }

    std::int32_t cap_vertex(engine::Vector3<float> const& point, engine::Vector2<float> const& scale) const {
        auto const position = local(point);
        builder->texture_coordinate = {.x = position.x * scale.x, .y = position.y * scale.y};
        return builder->add_vertex(point);
    }

    std::int32_t vertex_at(engine::Vector3<float> const& point, engine::Vector2<float> const& coordinate) const {
        builder->texture_coordinate = coordinate;
        return builder->add_vertex(point);
    }
};

void add_cap_vertices(Emitter const& emitter, std::array<engine::Vector3<float>, 10> const& points, engine::Vector2<float> const& scale) {
    for (auto const& point : points) {
        emitter.cap_vertex(point, scale);
    }
}
}

void NLFinalRenderElement::build_station_floor_mesh(engine::JobState* job_state, CoasterIntern* intern, PathTable* table, ModelColorDetail detail,
                                                    CoasterStyleSettings* settings, NLSection* section, bool variant, StationPair* pair,
                                                    engine::OccluderMeshList* occluders, std::int32_t occluder_value, bool occluder_flag) {
    auto* const coaster = const_cast<NLCoaster*>(section->coaster);
    auto* const park = coaster->park;
    auto* const style = coaster->style.get();
    auto* const terrain = park->terrain.get();
    StationLayout layout(section, pair);
    StationGateExtents extents;
    extents.compute(&layout);
    auto const& station = style->station;
    auto const station_x = station.x;
    auto const station_y = station.y;
    auto const floor_height = station.floor_height;
    auto const upper_width = station.upper_width;
    auto const inner_height = station.inner_height;
    auto const inner_width = station.inner_width;
    auto const wall_limit = extents.thickness * 2.0f + upper_width;
    auto const wall_width = inner_width < wall_limit ? wall_limit : inner_width;
    auto const raised_floor = inner_height > floor_height ? inner_height : 0.0;
    ScopedCreationMeshBuilder scoped_builder;
    auto* const builder = scoped_builder.builder;
    auto const station_material = [](char const* path_text, bool box_mapped) {
        auto material = engine::Material::create();
        material->color = 0xffffffffU;
        material->set_specular(0xff333333U, 0x1eu);
        {
            engine::FilePath path(path_text);
            material->set_texture_moved(path);
        }
        if (box_mapped) {
            material->flags = material->flags | box_mapping_flag;
        }
        return material;
    };
    extents.first_scale = {.x = FIRST_TEXTURE_SCALE, .y = FIRST_TEXTURE_SCALE};
    extents.first_material.reset(station_material("base:data/stations/standard/brick1.jpg", true).release_ownership());
    auto brick_second = station_material("base:data/stations/standard/brick2.jpg", true);
    auto concrete = station_material("base:data/stations/standard/concrete1.jpg", true);
    extents.second_scale = {.x = SECOND_TEXTURE_SCALE, .y = SECOND_TEXTURE_SCALE};
    extents.second_material.reset(station_material("base:data/stations/standard/concrete1.jpg", true).release_ownership());
    auto danger = station_material("base:data/stations/standard/danger2.png", false);
    auto const segment_count = layout.segment_count;
    auto const* const owner = static_cast<NLSection const*>(layout.section);
    auto const double_sided = layout.double_sided_entrance;
    auto const left_overhang = left_overhang_of_owner(owner, double_sided);
    auto const right_overhang = right_overhang_of_owner(owner, double_sided);
    auto const side_limit = layout.gate_x < layout.post_x ? layout.post_x : layout.gate_x;
    auto const span = layout.upper_width * 0.5 + side_limit;
    auto const level_height = station_y - floor_height;
    auto const cut_height = static_cast<float>(station_y - (raised_floor < floor_height ? floor_height : raised_floor));
    auto const matches_first = layout.has_parallel_section && layout.section == layout.first_section;
    auto const matches_second = layout.has_parallel_section && layout.section == layout.second_section;
    auto const shifts_first = matches_first;
    auto const shifts_second = !matches_first && matches_second;
    auto const first_scale = extents.first_scale;
    auto const second_scale = extents.second_scale;
    auto* const first_material = extents.first_material.get();
    auto* const second_material = extents.second_material.get();
    engine::Matrix4x3rm<float> frame;
    if (segment_count >= 0) {
        std::array<engine::Vector3<float>, 6> const local_points = {{
            {static_cast<float>(extents.thickness - (left_overhang + span)), level_height, 0.0f},
            {static_cast<float>(wall_width * -0.5 + station_x), level_height, 0.0f},
            {static_cast<float>(wall_width * -0.5 + station_x), cut_height, 0.0f},
            {static_cast<float>(wall_width * 0.5 + station_x), cut_height, 0.0f},
            {static_cast<float>(wall_width * 0.5 + station_x), level_height, 0.0f},
            {static_cast<float>((span + right_overhang) - extents.thickness), level_height, 0.0f},
        }};
        std::array<engine::Vector3<float>, 10> points;
        std::array<engine::Vector3<float>, 10> previous;
        std::array<double, 6> lengths = {};
        std::int32_t previous_base = 0;
        Emitter const emitter = {.builder = builder, .frame = &frame};
        for (std::int32_t index = 0; index != segment_count + 1; ++index) {
            double offset = 0.0;
            if (index == 0) {
                offset = extents.thickness;
            } else if (segment_count == index) {
                offset = -extents.thickness;
            }
            auto gap = layout.segment_frame(frame, index, segment_count, true, true, offset);
            previous = points;
            auto local = local_points;
            if (shifts_first) {
                local[0].x = static_cast<float>(gap * -0.5 + static_cast<double>(local[0].x));
                points[0] = transformed_point(frame, local[0]);
                gap = -gap;
                for (std::size_t point = 1; point != 5; ++point) {
                    local[point].x = static_cast<float>(gap * 0.5 + static_cast<double>(local[point].x));
                    points[point] = transformed_point(frame, local[point]);
                }
                local[5].x = 0.0f;
                points[5] = transformed_point(frame, local[5]);
            } else if (shifts_second) {
                local[0].x = 0.0f;
                points[0] = transformed_point(frame, local[0]);
                for (std::size_t point = 1; point != 6; ++point) {
                    local[point].x = static_cast<float>(gap * 0.5 + static_cast<double>(local[point].x));
                    points[point] = transformed_point(frame, local[point]);
                }
            } else {
                for (std::size_t point = 0; point != 6; ++point) {
                    points[point] = transformed_point(frame, local[point]);
                }
            }
            float ground = 0.0f;
            if (terrain != nullptr) {
                std::array<float, 6> heights;
                for (std::size_t point = 0; point != 6; ++point) {
                    engine::Vector3<float> position = {.x = points[point].x, .y = 0.0f, .z = points[point].z};
                    engine::Vector3<float> normal;
                    terrain->height_and_normal_at(position, normal, false);
                    heights[point] = position.y;
                }
                ground = heights[1] < heights[0] ? heights[1] : heights[0];
                for (std::size_t point = 2; point != 6; ++point) {
                    ground = heights[point] < ground ? heights[point] : ground;
                }
            }
            points[6] = points[5];
            points[7] = points[4];
            points[6].y = ground;
            points[7].y = ground;
            points[8] = points[1];
            points[9] = points[0];
            points[8].y = ground;
            points[9].y = ground;
            if (index == 0) {
                builder->normal = engine::column_at(frame, 2);
                auto const cap_base = builder->vertex_count();
                add_cap_vertices(emitter, points, first_scale);
                builder->set_default_material(first_material);
                builder->add_face(cap_base + 2, cap_base + 1, cap_base, nullptr);
                builder->add_face(cap_base + 9, cap_base + 2, cap_base, nullptr);
                builder->add_face(cap_base + 9, cap_base + 8, cap_base + 2, nullptr);
                builder->add_quad(cap_base + 2, cap_base + 8, cap_base + 7, cap_base + 3, nullptr);
                builder->add_face(cap_base + 3, cap_base + 7, cap_base + 6, nullptr);
                builder->add_face(cap_base + 3, cap_base + 6, cap_base + 5, nullptr);
                builder->add_face(cap_base + 4, cap_base + 3, cap_base + 5, nullptr);
            } else {
                for (std::size_t point = 0; point != 6; ++point) {
                    lengths[point] = lengths[point] + static_cast<double>(engine::length(points[point] - previous[point]));
                }
            }
            if (segment_count == index) {
                builder->normal = engine::negated(engine::column_at(frame, 2));
                auto const cap_base = builder->vertex_count();
                add_cap_vertices(emitter, points, first_scale);
                builder->set_default_material(first_material);
                builder->add_face(cap_base, cap_base + 1, cap_base + 2, nullptr);
                builder->add_face(cap_base, cap_base + 2, cap_base + 9, nullptr);
                builder->add_face(cap_base + 2, cap_base + 8, cap_base + 9, nullptr);
                builder->add_quad(cap_base + 3, cap_base + 7, cap_base + 8, cap_base + 2, nullptr);
                builder->add_face(cap_base + 6, cap_base + 7, cap_base + 3, nullptr);
                builder->add_face(cap_base + 5, cap_base + 6, cap_base + 3, nullptr);
                builder->add_face(cap_base + 5, cap_base + 3, cap_base + 4, nullptr);
            }
            auto const right = engine::column_at(frame, 0);
            auto const up = engine::column_at(frame, 1);
            auto const negative_right = engine::negated(engine::column_at(frame, 0));
            auto const base = builder->vertex_count();
            builder->normal = right;
            auto const length_one = static_cast<float>(lengths[1]);
            auto const first_local = emitter.local(points[1]);
            auto const first_index = emitter.vertex_at(points[1], {.x = length_one, .y = first_local.y + first_local.y});
            auto const second_local = emitter.local(points[2]);
            auto const second_index = emitter.vertex_at(points[2], {.x = length_one, .y = second_local.y + second_local.y});
            builder->normal = up;
            auto const middle_length = static_cast<float>((lengths[2] + lengths[3]) * 0.5);
            auto const third_local = emitter.local(points[2]);
            auto const third_index =
                emitter.vertex_at(points[2], {.x = third_local.x * WALL_TEXTURE_SCALE, .y = middle_length * WALL_TEXTURE_SCALE});
            auto const fourth_local = emitter.local(points[3]);
            auto const fourth_index =
                emitter.vertex_at(points[3], {.x = fourth_local.x * WALL_TEXTURE_SCALE, .y = middle_length * WALL_TEXTURE_SCALE});
            builder->normal = negative_right;
            auto const length_four = static_cast<float>(lengths[4]);
            auto const fifth_local = emitter.local(points[3]);
            auto const fifth_index = emitter.vertex_at(points[3], {.x = length_four, .y = fifth_local.y + fifth_local.y});
            auto const sixth_local = emitter.local(points[4]);
            auto const sixth_index = emitter.vertex_at(points[4], {.x = length_four, .y = sixth_local.y + sixth_local.y});
            builder->normal = right;
            auto const length_five = static_cast<float>(lengths[5]);
            auto const seventh_local = emitter.local(points[5]);
            auto const seventh_index =
                emitter.vertex_at(points[5], {.x = length_five * first_scale.x, .y = seventh_local.y * first_scale.y});
            auto const eighth_local = emitter.local(points[6]);
            auto const eighth_index =
                emitter.vertex_at(points[6], {.x = length_five * first_scale.x, .y = eighth_local.y * first_scale.y});
            builder->normal = negative_right;
            auto const length_zero = static_cast<float>(lengths[0]);
            auto const ninth_local = emitter.local(points[9]);
            auto const ninth_index =
                emitter.vertex_at(points[9], {.x = length_zero * first_scale.x, .y = ninth_local.y * first_scale.y});
            auto const tenth_local = emitter.local(points[0]);
            auto const tenth_index =
                emitter.vertex_at(points[0], {.x = length_zero * first_scale.x, .y = tenth_local.y * first_scale.y});
            if (index != 0) {
                if (inner_height > floor_height) {
                    builder->add_quad(second_index, first_index, previous_base, previous_base + 1, brick_second.get());
                }
                builder->add_quad(fourth_index, third_index, previous_base + 2, previous_base + 3, concrete.get());
                if (inner_height > floor_height) {
                    builder->add_quad(sixth_index, fifth_index, previous_base + 4, previous_base + 5, brick_second.get());
                }
                if (!matches_first) {
                    builder->add_quad(eighth_index, seventh_index, previous_base + 6, previous_base + 7, first_material);
                }
                if (!matches_second) {
                    builder->add_quad(tenth_index, ninth_index, previous_base + 8, previous_base + 9, first_material);
                }
            }
            previous_base = base;
        }
    }
    if (segment_count >= 0) {
        auto const station_height = static_cast<float>(station_y);
        std::array<engine::Vector3<float>, 10> const local_points = {{
            {static_cast<float>(-(left_overhang + span)), station_height, 0.0f},
            {static_cast<float>((upper_width * -0.5 + station_x) + -0.25), station_height, 0.0f},
            {static_cast<float>(upper_width * -0.5 + station_x), station_height, 0.0f},
            {static_cast<float>(upper_width * -0.5 + station_x), level_height, 0.0f},
            {-static_cast<float>(span + left_overhang), level_height, 0.0f},
            {static_cast<float>(upper_width * 0.5 + station_x), station_height, 0.0f},
            {static_cast<float>((upper_width * 0.5 + station_x) + 0.25), station_height, 0.0f},
            {static_cast<float>(span + right_overhang), station_height, 0.0f},
            {static_cast<float>(span + right_overhang), level_height, 0.0f},
            {static_cast<float>(upper_width * 0.5 + station_x), level_height, 0.0f},
        }};
        std::array<engine::Vector3<float>, 10> points;
        std::array<engine::Vector3<float>, 10> previous;
        std::array<double, 10> lengths = {};
        std::int32_t previous_base = 0;
        Emitter const emitter = {.builder = builder, .frame = &frame};
        for (std::int32_t index = 0; index != segment_count + 1; ++index) {
            auto gap = layout.segment_frame(frame, index, segment_count, true, true, 0.0);
            previous = points;
            auto local = local_points;
            if (shifts_first) {
                local[0].x = static_cast<float>(gap * -0.5 + static_cast<double>(local[0].x));
                points[0] = transformed_point(frame, local[0]);
                gap = -gap;
                for (std::size_t point = 1; point != 10; ++point) {
                    local[point].x = static_cast<float>(gap * 0.5 + static_cast<double>(local[point].x));
                    points[point] = transformed_point(frame, local[point]);
                }
                local[7].x = 0.0f;
                local[8].x = 0.0f;
                points[7] = transformed_point(frame, local[7]);
                points[8] = transformed_point(frame, local[8]);
            } else if (shifts_second) {
                for (std::size_t point = 0; point != 10; ++point) {
                    local[point].x = static_cast<float>(gap * 0.5 + static_cast<double>(local[point].x));
                    points[point] = transformed_point(frame, local[point]);
                }
                local[0].x = 0.0f;
                local[4].x = 0.0f;
                points[0] = transformed_point(frame, local[0]);
                points[4] = transformed_point(frame, local[4]);
            } else {
                for (std::size_t point = 0; point != 10; ++point) {
                    points[point] = transformed_point(frame, local[point]);
                }
            }
            if (index == 0) {
                builder->normal = engine::column_at(frame, 2);
                auto const cap_base = builder->vertex_count();
                add_cap_vertices(emitter, points, second_scale);
                builder->set_default_material(second_material);
                builder->add_face(cap_base + 1, cap_base, cap_base + 4, nullptr);
                builder->add_face(cap_base + 1, cap_base + 4, cap_base + 3, nullptr);
                builder->add_face(cap_base + 1, cap_base + 3, cap_base + 2, nullptr);
                builder->add_face(cap_base + 6, cap_base + 5, cap_base + 9, nullptr);
                builder->add_face(cap_base + 6, cap_base + 9, cap_base + 8, nullptr);
                builder->add_face(cap_base + 6, cap_base + 8, cap_base + 7, nullptr);
            } else {
                for (std::size_t point : {0, 2, 3, 4, 5, 6, 7, 8, 9}) {
                    lengths[point] = lengths[point] + static_cast<double>(engine::length(points[point] - previous[point]));
                }
            }
            if (segment_count == index) {
                builder->normal = engine::negated(engine::column_at(frame, 2));
                auto const cap_base = builder->vertex_count();
                add_cap_vertices(emitter, points, second_scale);
                builder->set_default_material(second_material);
                builder->add_face(cap_base + 1, cap_base + 4, cap_base, nullptr);
                builder->add_face(cap_base + 1, cap_base + 3, cap_base + 4, nullptr);
                builder->add_face(cap_base + 1, cap_base + 2, cap_base + 3, nullptr);
                builder->add_face(cap_base + 6, cap_base + 9, cap_base + 5, nullptr);
                builder->add_face(cap_base + 6, cap_base + 8, cap_base + 9, nullptr);
                builder->add_face(cap_base + 6, cap_base + 7, cap_base + 8, nullptr);
            }
            auto const right = engine::column_at(frame, 0);
            auto const up = engine::column_at(frame, 1);
            auto const negative_right = engine::negated(engine::column_at(frame, 0));
            auto const negative_up = engine::negated(engine::column_at(frame, 1));
            auto const base = builder->vertex_count();
            auto const scaled = [&](float first, float second) {
                return engine::Vector2<float>{.x = first * second_scale.x, .y = second * second_scale.y};
            };
            builder->normal = up;
            auto const length_zero = static_cast<float>(lengths[0]);
            auto const e1 = emitter.vertex_at(points[0], scaled(emitter.local(points[0]).x, length_zero));
            auto const e2 = emitter.vertex_at(points[1], scaled(emitter.local(points[1]).x, length_zero));
            auto const length_two = static_cast<float>((lengths[2] * 4.0) * 0.25);
            auto const e3 = emitter.vertex_at(points[1], {.x = length_two, .y = 0.0f});
            auto const e4 = emitter.vertex_at(points[2], {.x = length_two, .y = 1.0f});
            builder->normal = right;
            auto const length_two_exact = static_cast<float>(lengths[2]);
            auto const e5 = emitter.vertex_at(points[2], scaled(emitter.local(points[2]).y, length_two_exact));
            auto const e6 = emitter.vertex_at(points[3], scaled(emitter.local(points[3]).y, length_two_exact));
            builder->normal = negative_up;
            auto const e7 = emitter.vertex_at(points[3], scaled(emitter.local(points[3]).x, static_cast<float>(lengths[3])));
            auto const e8 = emitter.vertex_at(points[4], scaled(emitter.local(points[4]).x, static_cast<float>(lengths[4])));
            builder->normal = negative_right;
            auto const e9 = emitter.vertex_at(points[4], scaled(emitter.local(points[4]).y, length_zero));
            auto const e10 = emitter.vertex_at(points[0], scaled(emitter.local(points[0]).y, length_zero));
            builder->normal = up;
            auto const length_six = static_cast<float>((lengths[6] * 4.0) * 0.25);
            auto const e11 = emitter.vertex_at(points[5], {.x = length_six, .y = 1.0f});
            auto const e12 = emitter.vertex_at(points[6], {.x = length_six, .y = 0.0f});
            auto const length_seven = static_cast<float>(lengths[7]);
            auto const e13 = emitter.vertex_at(points[6], scaled(emitter.local(points[6]).x, length_seven));
            auto const e14 = emitter.vertex_at(points[7], scaled(emitter.local(points[7]).x, length_seven));
            builder->normal = right;
            auto const e15 = emitter.vertex_at(points[7], scaled(emitter.local(points[7]).y, length_seven));
            auto const e16 = emitter.vertex_at(points[8], scaled(emitter.local(points[8]).y, length_seven));
            builder->normal = negative_up;
            auto const e17 = emitter.vertex_at(points[8], scaled(emitter.local(points[8]).x, static_cast<float>(lengths[8])));
            auto const e18 = emitter.vertex_at(points[9], scaled(emitter.local(points[9]).x, static_cast<float>(lengths[9])));
            builder->normal = negative_right;
            auto const length_five = static_cast<float>(lengths[5]);
            auto const e19 = emitter.vertex_at(points[9], scaled(emitter.local(points[9]).y, length_five));
            auto const e20 = emitter.vertex_at(points[5], scaled(emitter.local(points[5]).y, length_five));
            if (index != 0) {
                builder->add_quad(e4, e3, previous_base + 2, previous_base + 3, danger.get());
                builder->add_quad(e6, e5, previous_base + 4, previous_base + 5, second_material);
                builder->add_quad(e2, e1, previous_base, previous_base + 1, second_material);
                builder->add_quad(e8, e7, previous_base + 6, previous_base + 7, second_material);
                if (!matches_second) {
                    builder->add_quad(e10, e9, previous_base + 8, previous_base + 9, second_material);
                }
                builder->add_quad(e12, e11, previous_base + 10, previous_base + 11, danger.get());
                builder->add_quad(e20, e19, previous_base + 0x12, previous_base + 0x13, second_material);
                builder->add_quad(e14, e13, previous_base + 0xc, previous_base + 0xd, second_material);
                builder->add_quad(e18, e17, previous_base + 0x10, previous_base + 0x11, second_material);
                if (!matches_first) {
                    builder->add_quad(e16, e15, previous_base + 0xe, previous_base + 0xf, second_material);
                }
            }
            previous_base = base;
        }
    }
    layout.build_floor_walls(&extents, builder);
    if (section->settings.control_panel == StationControlPanelOption::automatic && static_cast<std::int32_t>(coaster->trains.size()) >= 1) {
        auto const switch_off = !owner->settings.right_entrance;
        auto const gates_active = owner->settings.gates_disabled == 0 || double_sided;
        auto const choice = section->settings.exit_stairs;
        engine::Matrix4x3rm<float> panel_frame;
        if (choice == StationStairs::end_front || choice == StationStairs::end_side) {
            auto const candidate = extents.front_z + -0.7f;
            auto const distance = (!(candidate < PANEL_FRONT_LIMIT) && !double_sided) ? candidate : PANEL_FRONT_LIMIT;
            layout.segment_frame(panel_frame, 0, segment_count, true, false, distance);
        } else {
            auto const candidate = 0.7f - extents.rear_z;
            auto const distance = (!(candidate > PANEL_REAR_LIMIT) && !double_sided) ? candidate : PANEL_REAR_LIMIT;
            layout.segment_frame(panel_frame, segment_count, segment_count, true, false, distance);
        }
        auto const side = extents.half_width + 0.34f;
        engine::Matrix4x3rm<float> rotation;
        float side_offset;
        if (gates_active != switch_off) {
            rotation.set_rotation_around_y(engine::radians(-90.0f));
            side_offset = -side;
        } else {
            rotation.set_rotation_around_y(engine::radians(90.0f));
            side_offset = side;
        }
        rotation.rows[0][3] = side_offset;
        rotation.rows[1][3] = station_y + 0.0f;
        rotation.rows[2][3] = 0.0f;
        panel_frame = panel_frame * rotation;
        if (!park->control_panel_position_obstructed(&panel_frame)) {
            build_station_control_panel(job_state, section, coaster, intern, &panel_frame, 0);
        }
    }
    builder->mesh->remove_unreferenced_vertices();
    {
        auto* const model = new engine::Model();
        engine::IntrusivePointer<engine::Model> model_holder{model};
        model->add_mesh(builder->mesh.get());
        model->update_material_list();
        if (occluders != nullptr) {
            occluders->build_from_model(model);
        }
        FinalRenderModelFlags model_flags = {};
        model_flags.apply_level_of_detail_flags(detail);
        create_final_render_objects_from_model(job_state, table, model, settings,
                                               &model_flags, nullptr);
        apply_box_texture_mapping(model, {});
        model->update_material_list();
        engine::ShaderFlag attach_flags{};
        attach_model(job_state, table, model, &attach_flags, occluder_value, occluder_flag);
    }
    if (variant) {
        auto const secondary_mesh = builder->mesh->create_secondary_mesh(false);
        set_mesh_reference(secondary_mesh.get());
    }
}

namespace {
constexpr std::int32_t UPPER_LAYER = 1;
}

void NLFinalRenderElement::build_support_flange_element(engine::JobState* job_state, GameObjectRegistrationTarget* target, PathTable* table,
                                                        SupportFooterColor const* color, bool profile_beam, engine::Matrix4x3rm<float> const* frame,
                                                        bool position_flag, float width, float height, float sky_light_factor, bool before_end, bool,
                                                        std::int32_t sides, bool near_detail, bool create_secondary, std::int32_t attach_level,
                                                        bool apply_instancing_flags) {
    auto* const context = job_state;
    auto* const style = table;
    ScopedCreationMeshBuilder scoped_builder;
    auto* const builder = scoped_builder.builder;
    builder->push_matrix();
    builder->multiply(*frame);
    auto fasteners_placed = false;
    {
        engine::IntrusivePointer<engine::RefObject> material;
        if (color->tinted) {
            std::uint16_t const material_options = sky_light_factor != 1.0f;
            material = cached_autometal_material(table, context, &material_options);
        } else {
            std::uint16_t const material_options = 0;
            material = cached_autometal_color_material(table, context, static_cast<std::uint32_t>(color->color), &material_options);
        }
        auto const places_fasteners = static_cast<std::int32_t>(near_detail);
        if (profile_beam) {
            if (position_flag) {
                build_support_plate_bolts(context, builder, target, style, places_fasteners, material.get(), UPPER_LAYER, width, height,
                                          sky_light_factor);
            }
            if (before_end) {
                build_support_plate_nuts(context, builder, target, style, places_fasteners, material.get(), UPPER_LAYER, width, height,
                                         sky_light_factor);
            }
            fasteners_placed = position_flag || before_end;
        } else {
            if (position_flag) {
                build_support_flange_bolt_ring(context, builder, target, style, sides, places_fasteners, material.get(), UPPER_LAYER, 0.0f, 0.0f,
                                               0.0f, width * 0.5f, sky_light_factor);
            }
            if (before_end) {
                build_support_flange_nut_ring(context, builder, target, style, sides, places_fasteners, material.get(), UPPER_LAYER, 0.0f, 0.0f,
                                              0.0f, width * 0.5f, sky_light_factor);
            }
        }
    }
    builder->pop_matrix();
    {
        auto* const model = new engine::Model();
        engine::IntrusivePointer<engine::Model> model_holder{model};
        model->add_mesh(builder->mesh.get());
        model->update_material_list();
        if (fasteners_placed) {
            apply_box_texture_mapping(model, {.randomizes_offset = true});
        }
        CoasterStyleSettings settings;
        settings.wear_type = color->wear_type;
        FinalRenderModelFlags model_flags = {};
        create_final_render_objects_from_model(context, style, model, &settings, &model_flags, nullptr);
        engine::ShaderFlag attach_flags{};
        attach_model(job_state, table, model, &attach_flags, attach_level, apply_instancing_flags);
        model_holder.reset();
        if (builder->mesh != nullptr && create_secondary) {
            auto const secondary_mesh = builder->mesh->create_secondary_mesh(false);
            set_mesh_reference(secondary_mesh.get());
        }
    }
}

void NLFinalRenderElement::build_gate_lod_element(engine::JobState* job_state, PathTable* table, ModelColorDetail detail,
                                                  CoasterStyleSettings* settings, CreationMesh* mesh, std::int32_t attach_level,
                                                  bool with_secondary_mesh, bool apply_instancing_flags) {
    auto* const model = new engine::Model();
    engine::IntrusivePointer<engine::Model> holder{model};
    model->add_mesh(mesh);
    model->update_material_list();
    FinalRenderModelFlags model_flags = {};
    model_flags.apply_level_of_detail_flags(detail);
    create_final_render_objects_from_model(job_state, table, model, settings,
                                           &model_flags, nullptr);
    apply_box_texture_mapping(model, {});
    model->update_material_list();
    engine::ShaderFlag attach_flags{};
    attach_model(job_state, table, model, &attach_flags, attach_level, apply_instancing_flags);
    if (with_secondary_mesh) {
        auto const secondary_mesh = mesh->create_secondary_mesh(false);
        set_mesh_reference(secondary_mesh.get());
    }
}

namespace {
constexpr std::uint8_t BRAKE_PLATE_WEAR_INDEX = 2;

using Vector3 = engine::Vector3<float>;

constexpr auto LONG_INNER_HEIGHT = 0.05715f;

constexpr auto ROOF_EDGE_EXTENSION = 0.0762f;

constexpr auto ROOF_BACK_SURFACE_PARAMETERS = engine::Vector4<float>{.x = 0.0F, .y = 0.8f, .z = 0.0F, .w = 0.0F};

constexpr std::uint32_t occluder_material_flag = 0x200;

constexpr std::uint32_t SPECULAR_SHININESS = 0x4d;

constexpr std::uint32_t textured_material_flag = 0x2;

constexpr std::uint32_t roof_back_flag_mask = 0xfffcffff;

constexpr std::uint32_t roof_back_flag_bit = 0x10000;

constexpr std::uint16_t file_material_option = 0x8;

struct SurfaceDimensions {
    float edge_extension;
    float outer_height;
    float inner_height;
};

SurfaceDimensions surface_dimensions(SteelCatwalkSurface surface, bool without_occluder) {
    if (surface == SteelCatwalkSurface::station_roof) {
        return {.edge_extension = ROOF_EDGE_EXTENSION, .outer_height = 0.127f, .inner_height = 0.13335f};
    }
    if (surface == SteelCatwalkSurface::corrugated_roof) {
        return {.edge_extension = ROOF_EDGE_EXTENSION, .outer_height = 0.0508f, .inner_height = LONG_INNER_HEIGHT};
    }
    if (without_occluder) {
        return {.edge_extension = 0.00635f, .outer_height = 0.0254f, .inner_height = 0.03175f};
    }
    return {.edge_extension = 0.0127f, .outer_height = 0.0508f, .inner_height = LONG_INNER_HEIGHT};
}

std::int32_t lattice_coordinate(float value) {
    auto const scaled = value * 10.0F;
    auto const rounding_offset = !(scaled >= 0.0F) ? -0.49999988f : 0.5F;
    return static_cast<std::int32_t>(scaled + rounding_offset);
}

Vector3 offset_point(Vector3 const& point, Vector3 const& normal, float distance) {
    return point + normal * distance;
}

engine::Material* create_material() {
    return new engine::Material();
}

void create_textured_catwalk_material(engine::IntrusivePointer<engine::RefObject>& holder, std::uint32_t color,
                                      char const* texture_path) {
    auto* const material = create_material();
    holder = engine::IntrusivePointer<engine::RefObject>(material);
    engine::PackedColor opaque_color{.channels = color};
    opaque_color.set_alpha(0xff);
    material->color = opaque_color.channels;
    material->set_specular(0xffb2b2b2, SPECULAR_SHININESS);
    engine::FilePath texture(texture_path);
    material->set_texture_moved(texture);
    material->flags |= textured_material_flag;
    engine::FilePath const directory("base:data/sounds/walk");
    assign_material_foot_step_sounds(*material, directory, "metal%d.wav");
}

void share_material(engine::IntrusivePointer<engine::RefObject>& bottom, engine::RefObject* material) {
    bottom = engine::IntrusivePointer<engine::RefObject>::retained(material);
}

struct CatwalkSurface {
    bool projected_texture_coordinates;
    bool noisy_texture_offsets;
    float lower_scale;
    float upper_scale;
};

struct SideDirections {
    Vector3 first_to_second;
    Vector3 fourth_to_third;
    Vector3 second_to_third;
    Vector3 first_to_fourth;
};

void apply_side_flags(Vector3* ring, SegmentQuadFlag flags, SideDirections const& directions, float extension) {
    if (has_flag(flags, SegmentQuadFlag::edge_first_second)) {
        ring[0] = ring[0] + directions.first_to_fourth * extension;
        ring[1] = ring[1] + directions.second_to_third * extension;
    }
    if (has_flag(flags, SegmentQuadFlag::edge_second_third)) {
        ring[1] = ring[1] - directions.first_to_second * extension;
        ring[2] = ring[2] - directions.fourth_to_third * extension;
    }
    if (has_flag(flags, SegmentQuadFlag::edge_third_fourth)) {
        ring[2] = ring[2] - directions.second_to_third * extension;
        ring[3] = ring[3] - directions.first_to_fourth * extension;
    }
    if (has_flag(flags, SegmentQuadFlag::edge_fourth_first)) {
        ring[0] = ring[0] + directions.first_to_second * extension;
        ring[3] = ring[3] + directions.fourth_to_third * extension;
    }
}
}

void NLFinalRenderElement::build_steel_catwalk_element(engine::JobState* job_state, SteelCatwalkSurface surface, PathTable* table,
                                                       ModelColorDetail detail, CoasterStyleSettings* settings, std::vector<SegmentQuad>* quads,
                                                       std::uint32_t first_color, std::uint64_t second_color, bool reflective,
                                                       bool sets_mesh_reference, engine::OccluderMeshList* occluder, std::int32_t attach_level,
                                                       bool apply_instancing_flags) {
    auto const color = static_cast<std::uint32_t>(second_color);
    auto const dimensions = surface_dimensions(surface, occluder == nullptr);
    CreationMeshBuilderScope builder_scope;
    auto* const builder = &builder_scope.builder;
    std::uint16_t const autometal_flags = reflective;
    engine::IntrusivePointer<engine::RefObject> default_material = cached_autometal_color_material(table, job_state, first_color, &autometal_flags);
    engine::IntrusivePointer<engine::RefObject> top_material;
    engine::IntrusivePointer<engine::RefObject> bottom_material;
    engine::IntrusivePointer<engine::RefObject> occluder_material;
    std::unique_ptr<CreationMeshBuilder> occluder_builder;
    engine::IntrusivePointer<engine::Model> occluder_model;
    if (occluder != nullptr) {
        auto* const material = create_material();
        occluder_material = engine::IntrusivePointer<engine::RefObject>(material);
        material->flags |= occluder_material_flag;
        occluder_builder = std::make_unique<CreationMeshBuilder>();
        auto* const model = new engine::Model();
        occluder_model = engine::IntrusivePointer<engine::Model>(model);
        model->add_material(material, true);
    }
    CatwalkSurface surface_parameters = {};
    switch (surface) {
    case SteelCatwalkSurface::catwalk_c:
        create_textured_catwalk_material(top_material, color, "base:data/textures/catwalk_textures/catwalk_c_for_modulate.png");
        share_material(bottom_material, top_material.get());
        surface_parameters = {.projected_texture_coordinates = false, .noisy_texture_offsets = true, .lower_scale = 12.0F, .upper_scale = 12.0F};
        break;
    case SteelCatwalkSurface::catwalk_floor:
        {
            MaterialTexturePath texture;
            texture.texture_group = 1;
            texture.surface_type = 0;
            texture.color = color;
            texture.adjusted_color = 0xffffffff;
            if (settings->wear_type == WearType::heavy) {
                engine::FilePath path("base:data/textures/catwalk_textures/brakplat/rusted");
                texture.path.assign_moved(path);
            } else if (settings->wear_type == WearType::light) {
                engine::FilePath path("base:data/textures/catwalk_textures/brakplat/new");
                texture.path.assign_moved(path);
            } else {
                engine::FilePath path("base:data/textures/catwalk_textures/brakplat/worn");
                texture.path.assign_moved(path);
            }
            texture.wear_index = BRAKE_PLATE_WEAR_INDEX;
            std::uint16_t const material_flags = static_cast<std::uint16_t>(autometal_flags | file_material_option);
            top_material = cached_file_material(table, job_state, nullptr, &texture, &material_flags);
        }
        surface_parameters = {.projected_texture_coordinates = false, .noisy_texture_offsets = true, .lower_scale = 0.75F, .upper_scale = 0.75F};
        if (top_material.get() != nullptr) {
            share_material(bottom_material, top_material.get());
        }
        break;
    case SteelCatwalkSurface::catwalk_b:
        create_textured_catwalk_material(top_material, color, "base:data/textures/catwalk_textures/catwalk_b_for_modulate.png");
        share_material(bottom_material, top_material.get());
        surface_parameters = {.projected_texture_coordinates = false, .noisy_texture_offsets = true, .lower_scale = 12.0F, .upper_scale = 12.0F};
        break;
    case SteelCatwalkSurface::station_roof:
        {
            {
                engine::FilePath roof_path("base:data/stations/standard/new roof/new_roof.nl2mat");
                top_material = find_material(table, job_state, roof_path);
            }
            auto* const material = create_material();
            bottom_material = engine::IntrusivePointer<engine::RefObject>(material);
            material->color = 0xffa0a0a0;
            material->set_specular(0xffb2b2b2, SPECULAR_SHININESS);
            {
                engine::FilePath back_path("base:data/stations/standard/steel-roof-back.jpg");
                material->set_texture_moved(back_path);
            }
            material->flags = (material->flags & roof_back_flag_mask) | roof_back_flag_bit;
            material->surface_parameters = ROOF_BACK_SURFACE_PARAMETERS;
            surface_parameters = {.projected_texture_coordinates = false, .noisy_texture_offsets = false, .lower_scale = 1.25F, .upper_scale = 0.46f};
        }
        break;
    case SteelCatwalkSurface::corrugated_metal:
    case SteelCatwalkSurface::corrugated_roof:
        {
            MaterialTexturePath texture;
            {
                engine::FilePath path("base:data/stations/storage/corrugated_metal_worn");
                texture.path.assign_moved(path);
            }
            texture.texture_group |= 1;
            texture.surface_type = 0;
            texture.wear_index = 0;
            texture.color = color;
            texture.adjusted_color = color;
            std::uint16_t const material_flags = static_cast<std::uint16_t>(autometal_flags | file_material_option);
            top_material = cached_file_material(table, job_state, nullptr, &texture, &material_flags);
        }
        surface_parameters = {.projected_texture_coordinates = surface == SteelCatwalkSurface::corrugated_metal,
                              .noisy_texture_offsets = false,
                              .lower_scale = 0.5F,
                              .upper_scale = 0.5F};
        if (top_material.get() != nullptr) {
            share_material(bottom_material, top_material.get());
        }
        break;
    case SteelCatwalkSurface::catwalk_a:
        create_textured_catwalk_material(top_material, color, "base:data/textures/catwalk_textures/catwalk_a_for_modulate.png");
        share_material(bottom_material, top_material.get());
        surface_parameters = {.projected_texture_coordinates = false, .noisy_texture_offsets = true, .lower_scale = 15.0F, .upper_scale = 15.0F};
        break;
    }
    auto const half_inner = dimensions.inner_height * 0.5F;
    auto const half_outer = 0.5F * dimensions.outer_height;
    auto const height_difference = dimensions.outer_height - dimensions.inner_height;
    auto const middle = static_cast<float>(static_cast<double>(height_difference) * -0.5 + static_cast<double>(dimensions.outer_height));
    auto const half_difference = height_difference * 0.5F;
    auto const negative_half_inner = -half_inner;
    auto const negative_half_outer = -half_outer;
    auto const extension = dimensions.edge_extension;
    if (!quads->empty()) {
        std::size_t index = 0;
        do {
            auto const& quad = (*quads)[index];
            auto const& first_corner = quad.corners[0];
            auto const& second_corner = quad.corners[1];
            auto const& third_corner = quad.corners[2];
            auto const& fourth_corner = quad.corners[3];
            auto const flags = quad.flags;
            auto const raised = has_flag(flags, SegmentQuadFlag::raised);
            auto const face_lower = raised ? 0.0F : negative_half_outer;
            auto const face_upper = raised ? dimensions.outer_height : half_outer;
            auto const wall_lower = raised ? half_difference : negative_half_inner;
            auto const wall_upper = raised ? middle : half_inner;
            if (occluder != nullptr) {
                occluder_builder->set_default_material(occluder_material.get());
                occluder_builder->add_flat_quad(first_corner, second_corner, third_corner, fourth_corner, nullptr);
                occluder_builder->add_flat_quad(fourth_corner, third_corner, second_corner, first_corner, nullptr);
            }
            float u_offset = 0.0F;
            float v_offset = 0.0F;
            if (surface_parameters.noisy_texture_offsets) {
                auto const sum_x = first_corner.x + second_corner.x + third_corner.x + fourth_corner.x;
                auto const sum_y = first_corner.y + second_corner.y + third_corner.y + fourth_corner.y;
                auto const sum_z = first_corner.z + second_corner.z + third_corner.z + fourth_corner.z;
                auto const lattice_x = lattice_coordinate(sum_x * 0.25F);
                auto const lattice_y = lattice_coordinate(sum_y * 0.25F);
                auto const lattice_z = lattice_coordinate(sum_z * 0.25F);
                u_offset = engine::value_noise_lattice(lattice_x, lattice_y, lattice_z);
                v_offset = engine::value_noise_lattice(lattice_z, lattice_y, lattice_x);
            }
            std::array<Vector3, 4> top_normals;
            std::array<Vector3, 4> bottom_normals;
            bool triangle_surface;
            if (quad.triangle) {
                triangle_surface = true;
                if (!quad.computes_normals) {
                    top_normals = quad.normals;
                } else {
                    Vector3 normal;
                    engine::triangle_normal(first_corner, second_corner, third_corner, normal);
                    top_normals = {normal, normal, normal, normal};
                }
            } else {
                auto const degenerate =
                    third_corner.x == fourth_corner.x && third_corner.y == fourth_corner.y && third_corner.z == fourth_corner.z;
                if (!quad.computes_normals) {
                    triangle_surface = degenerate;
                    top_normals = quad.normals;
                } else if (!degenerate) {
                    Vector3 normal;
                    engine::quad_normal(first_corner, second_corner, third_corner, fourth_corner, normal);
                    triangle_surface = false;
                    top_normals = {normal, normal, normal, normal};
                } else {
                    Vector3 normal;
                    engine::triangle_normal(first_corner, second_corner, third_corner, normal);
                    triangle_surface = true;
                    top_normals = {normal, normal, normal, normal};
                }
            }
            if (!quad.flat_bottom_normals) {
                bottom_normals = top_normals;
            } else {
                Vector3 normal;
                if (!triangle_surface) {
                    engine::quad_normal(first_corner, second_corner, third_corner, fourth_corner, normal);
                } else {
                    engine::triangle_normal(first_corner, second_corner, third_corner, normal);
                }
                bottom_normals = {normal, normal, normal, normal};
            }
            SideDirections const directions = {
                .first_to_second = engine::normalized(second_corner - first_corner),
                .fourth_to_third = engine::normalized(third_corner - fourth_corner),
                .second_to_third = engine::normalized(third_corner - second_corner),
                .first_to_fourth = engine::normalized(fourth_corner - first_corner),
            };
            engine::Matrix3x3<float> frame;
            frame.set_identity();
            if (surface_parameters.projected_texture_coordinates) {
                Vector3 const up = {.x = 0.0F, .y = 1.0F, .z = 0.0F};
                Vector3 normal;
                engine::quad_normal(first_corner, second_corner, third_corner, fourth_corner, normal);
                Vector3 product;
                engine::cross_dispatched(up, normal, product);
                frame.columns[0] = engine::normalized(product);
                frame.columns[1] = up;
                frame.columns[2] = normal;
            } else {
                Vector3 product;
                engine::cross_dispatched(top_normals[0], directions.first_to_second, product);
                frame.columns[0] = directions.first_to_second;
                frame.columns[1] = engine::normalized(product);
                frame.columns[2] = top_normals[0];
            }
            frame.transpose();
            if (has_flag(flags, SegmentQuadFlag::sides)) {
                std::array<Vector3, 16> wall;
                for (std::size_t corner = 0; corner != 4; ++corner) {
                    wall[corner] = offset_point(quad.corners[corner], top_normals[corner], wall_lower);
                    wall[corner + 4] = wall[corner];
                }
                apply_side_flags(&wall[4], flags, directions, extension);
                for (std::size_t corner = 0; corner != 4; ++corner) {
                    wall[corner + 8] = offset_point(quad.corners[corner], top_normals[corner], wall_upper);
                    wall[corner + 12] = wall[corner + 8];
                }
                apply_side_flags(&wall[12], flags, directions, extension);
                std::array<std::int32_t, 8> upper_vertices;
                for (std::size_t vertex = 0; vertex != 8; ++vertex) {
                    builder->normal = top_normals[vertex % 4];
                    upper_vertices[vertex] = builder->add_vertex(wall[vertex + 8]);
                }
                builder->set_default_material(default_material.get());
                if (has_flag(flags, SegmentQuadFlag::edge_first_second)) {
                    builder->add_quad(upper_vertices[0], upper_vertices[1], upper_vertices[5], upper_vertices[4], nullptr);
                }
                if (has_flag(flags, SegmentQuadFlag::edge_second_third)) {
                    builder->add_quad(upper_vertices[1], upper_vertices[2], upper_vertices[6], upper_vertices[5], nullptr);
                }
                if (has_flag(flags, SegmentQuadFlag::edge_third_fourth)) {
                    builder->add_quad(upper_vertices[2], upper_vertices[3], upper_vertices[7], upper_vertices[6], nullptr);
                }
                if (has_flag(flags, SegmentQuadFlag::edge_fourth_first)) {
                    builder->add_quad(upper_vertices[3], upper_vertices[0], upper_vertices[4], upper_vertices[7], nullptr);
                }
                std::array<std::int32_t, 8> lower_vertices;
                for (std::size_t vertex = 0; vertex != 8; ++vertex) {
                    builder->normal = engine::negated(top_normals[vertex % 4]);
                    lower_vertices[vertex] = builder->add_vertex(wall[vertex]);
                }
                if (has_flag(flags, SegmentQuadFlag::edge_first_second)) {
                    builder->add_quad(lower_vertices[4], lower_vertices[5], lower_vertices[1], lower_vertices[0], nullptr);
                }
                if (has_flag(flags, SegmentQuadFlag::edge_second_third)) {
                    builder->add_quad(lower_vertices[5], lower_vertices[6], lower_vertices[2], lower_vertices[1], nullptr);
                }
                if (has_flag(flags, SegmentQuadFlag::edge_third_fourth)) {
                    builder->add_quad(lower_vertices[6], lower_vertices[7], lower_vertices[3], lower_vertices[2], nullptr);
                }
                if (has_flag(flags, SegmentQuadFlag::edge_fourth_first)) {
                    builder->add_quad(lower_vertices[7], lower_vertices[4], lower_vertices[0], lower_vertices[3], nullptr);
                }
                if (has_flag(flags, SegmentQuadFlag::edge_first_second)) {
                    builder->add_flat_quad(wall[0], wall[1], wall[9], wall[8], nullptr);
                }
                if (has_flag(flags, SegmentQuadFlag::edge_second_third)) {
                    builder->add_flat_quad(wall[1], wall[2], wall[10], wall[9], nullptr);
                }
                if (has_flag(flags, SegmentQuadFlag::edge_third_fourth)) {
                    builder->add_flat_quad(wall[2], wall[3], wall[11], wall[10], nullptr);
                }
                if (has_flag(flags, SegmentQuadFlag::edge_fourth_first)) {
                    builder->add_flat_quad(wall[3], wall[0], wall[8], wall[11], nullptr);
                }
                if (has_flag(flags, SegmentQuadFlag::edge_first_second)) {
                    builder->add_flat_quad(wall[5], wall[4], wall[12], wall[13], nullptr);
                }
                if (has_flag(flags, SegmentQuadFlag::edge_second_third)) {
                    builder->add_flat_quad(wall[6], wall[5], wall[13], wall[14], nullptr);
                }
                if (has_flag(flags, SegmentQuadFlag::edge_third_fourth)) {
                    builder->add_flat_quad(wall[7], wall[6], wall[14], wall[15], nullptr);
                }
                if (has_flag(flags, SegmentQuadFlag::edge_fourth_first)) {
                    builder->add_flat_quad(wall[4], wall[7], wall[15], wall[12], nullptr);
                }
            }
            std::array<Vector3, 8> face;
            for (std::size_t corner = 0; corner != 4; ++corner) {
                face[corner] = offset_point(quad.corners[corner], top_normals[corner], face_lower);
                face[corner + 4] = offset_point(quad.corners[corner], top_normals[corner], face_upper);
            }
            apply_side_flags(&face[0], flags, directions, extension);
            apply_side_flags(&face[4], flags, directions, extension);
            std::array<engine::Vector2<float>, 8> projected;
            if (has_flag(flags, SegmentQuadFlag::explicit_texture_coordinates)) {
                for (std::size_t corner = 0; corner != 4; ++corner) {
                    projected[corner] = quad.texture_coordinates[corner];
                    projected[corner + 4] = quad.texture_coordinates[corner];
                }
            } else {
                for (std::size_t vertex = 0; vertex != 8; ++vertex) {
                    auto const transformed = frame * face[vertex];
                    projected[vertex] = {.x = transformed.x, .y = transformed.y};
                }
            }
            std::array<engine::Vector2<float>, 8> coordinates;
            for (std::size_t vertex = 0; vertex != 8; ++vertex) {
                auto const scale = vertex < 4 ? surface_parameters.lower_scale : surface_parameters.upper_scale;
                coordinates[vertex] = {.x = engine::offset_by(u_offset, scale, projected[vertex].x),
                                       .y = engine::offset_by(v_offset, scale, projected[vertex].y)};
            }
            auto const add_face_vertex = [&](std::size_t corner, std::size_t vertex, bool lower) {
                builder->normal = lower ? engine::negated(bottom_normals[corner]) : bottom_normals[corner];
                builder->texture_coordinate = coordinates[vertex];
                return builder->add_vertex(face[vertex]);
            };
            if (triangle_surface) {
                auto const lower_first = add_face_vertex(0, 0, true);
                auto const lower_second = add_face_vertex(1, 1, true);
                auto const lower_third = add_face_vertex(2, 2, true);
                builder->add_face(lower_third, lower_second, lower_first, bottom_material.get());
                auto const upper_first = add_face_vertex(0, 4, false);
                auto const upper_second = add_face_vertex(1, 5, false);
                auto const upper_third = add_face_vertex(2, 6, false);
                builder->add_face(upper_first, upper_second, upper_third, top_material.get());
            } else {
                auto const lower_first = add_face_vertex(0, 0, true);
                auto const lower_second = add_face_vertex(1, 1, true);
                auto const lower_third = add_face_vertex(2, 2, true);
                auto const lower_fourth = add_face_vertex(3, 3, true);
                builder->add_quad(lower_fourth, lower_third, lower_second, lower_first, bottom_material.get());
                auto const upper_first = add_face_vertex(0, 4, false);
                auto const upper_second = add_face_vertex(1, 5, false);
                auto const upper_third = add_face_vertex(2, 6, false);
                auto const upper_fourth = add_face_vertex(3, 7, false);
                builder->add_quad(upper_first, upper_second, upper_third, upper_fourth, top_material.get());
            }
            ++index;
        } while (index < quads->size());
    }
    apply_box_texture_mapping(static_cast<engine::MeshBase*>(builder->mesh.get()), {});
    auto* const model = new engine::Model();
    engine::IntrusivePointer<engine::Model> model_holder{model};
    model->add_mesh(builder->mesh.get());
    model->update_material_list();
    FinalRenderModelFlags model_flags = {};
    model_flags.apply_level_of_detail_flags(detail);
    create_final_render_objects_from_model(job_state, table, model, settings,
                                           &model_flags, nullptr);
    engine::ShaderFlag attach_flags{};
    attach_model(job_state, table, model, &attach_flags, attach_level, apply_instancing_flags);
    model_holder.reset();
    default_material.reset();
    top_material.reset();
    bottom_material.reset();
    if (sets_mesh_reference) {
        auto const secondary_mesh = builder->mesh->create_secondary_mesh(false);
        set_mesh_reference(secondary_mesh.get());
    }
    if (occluder != nullptr && occluder_model.get() != nullptr) {
        if (occluder_builder != nullptr) {
            occluder_model->add_mesh(occluder_builder->mesh.get());
            occluder->build_from_model(occluder_model.get());
        }
        occluder_model.reset();
    }
}

void NLFinalRenderElement::build_support_footer_element(engine::JobState* context, GameObjectRegistrationTarget* target, PathTable* table,
                                                        SupportFooterDescription const* description, engine::Vector3<float> const* position,
                                                        float rotation, float value) {
    auto const cached = description->cached;
    CreationMeshBuilderScope scope;
    auto* const builder = &scope.builder;
    build_support_footer_model(context, target, table, description, position, builder, rotation, value);
    auto* const model = new engine::Model();
    engine::IntrusivePointer<engine::Model> model_holder{model};
    model->add_mesh(builder->mesh.get());
    model->update_material_list();
    FinalRenderModelFlags model_flags = {};
    model_flags.apply_level_of_detail_flags(description->model_color_detail);
    CoasterStyleSettings style;
    style.support_color = static_cast<std::uint32_t>(description->color.color);
    style.wear_type = description->color.wear_type;
    create_final_render_objects_from_model(context, table, model, &style, &model_flags,
                                           nullptr);
    auto attach_flags = cached ? engine::ShaderFlag::instanced : engine::ShaderFlag{};
    attach_model(context, table, model, &attach_flags, description->level_of_detail,
                          description->applies_instancing_flags);
    model_holder.reset();
    if (builder->mesh != nullptr && description->has_secondary_mesh) {
        auto const secondary_mesh = builder->mesh->create_secondary_mesh(false);
        set_mesh_reference(secondary_mesh.get());
    }
}
}
