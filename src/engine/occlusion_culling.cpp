#include "engine/occlusion_culling.hpp"
#include "engine/fatal_exception.hpp"
#include "engine/parallel_options.hpp"
#include "engine/parallel.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/allege.hpp"
#include "engine/entity_extra_data.hpp"
#include "engine/game_object.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/log_function.hpp"
#include "engine/moving_object.hpp"
#include "engine/octree.hpp"
#include "engine/program_environment.hpp"
#include "engine/projection.hpp"
#include "engine/render_view.hpp"
#include "engine/renderer.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/shadow_manager.hpp"
#include "engine/sound_layer_impl.hpp"
#include "engine/spin_lock.hpp"
#include "engine/system.hpp"
#include "engine/thread.hpp"
#include "engine/unit_interval.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cfloat>
#include <cmath>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <limits>
#include <memory>
#include <mutex>
#include <new>
#include <span>
#include <utility>

namespace engine {
namespace {
constexpr float HOLE = -std::numeric_limits<float>::max();

std::int32_t clamped_pixel(std::int32_t pixel, std::int32_t limit) {
    if (pixel > 0) {
        return std::min(pixel, limit);
    }
    return 0;
}

float reciprocal_or_zero(float w) {
    return !(w == 0) ? 1 / w : 0.0f;
}

FrustumOutcode frustum_outcode(Vector4<float> const& position) {
    auto const negative_w = -position.w;
    auto outcode = position.x < negative_w ? FrustumOutcode::left_plane : FrustumOutcode{};
    if (position.x > position.w) {
        outcode |= FrustumOutcode::right_plane;
    }
    if (position.y < negative_w) {
        outcode |= FrustumOutcode::bottom_plane;
    }
    if (position.y > position.w) {
        outcode |= FrustumOutcode::top_plane;
    }
    if (position.z < negative_w) {
        outcode |= FrustumOutcode::near_plane;
    }
    if (position.z > position.w) {
        outcode |= FrustumOutcode::far_plane;
    }
    return outcode;
}

float plane_distance(Vector4<float> const& plane, Vector4<float> const& position) {
    return position.x * plane.x + position.y * plane.y + position.z * plane.z + position.w * plane.w;
}

float lane_sum_distance(Vector4<float> const& plane, Vector4<float> const& position) {
    auto const product_x = plane.x * position.x;
    auto const product_y = plane.y * position.y;
    auto const product_z = plane.z * position.z;
    auto const product_w = plane.w * position.w;
    auto const sum = product_y + product_x;
    auto const with_z = product_z + sum;
    return product_w + with_z;
}

Vector4<float> difference(Vector4<float> const& left, Vector4<float> const& right) {
    return {.x = left.x - right.x, .y = left.y - right.y, .z = left.z - right.z, .w = left.w - right.w};
}

Vector4<float> scaled(Vector4<float> const& vector, float factor) {
    return {.x = vector.x * factor, .y = vector.y * factor, .z = vector.z * factor, .w = vector.w * factor};
}

Vector4<float> sum(Vector4<float> const& left, Vector4<float> const& right) {
    return {.x = left.x + right.x, .y = left.y + right.y, .z = left.z + right.z, .w = left.w + right.w};
}

float squared(float value) {
    return value * value;
}

float distance_to(Vector3<float> const& from, Vector3<float> const& to) {
    auto const squared_x = squared(from.x - to.x);
    auto const squared_y = squared(from.y - to.y);
    auto const planar = squared_x + squared_y;
    auto const squared_z = squared(from.z - to.z);
    auto const spatial = planar + squared_z;
    return std::sqrt(spatial);
}

float neighbour_maximum(float best, float neighbour) {
    if (neighbour == HOLE) {
        return best;
    }
    if (best == HOLE) {
        return neighbour;
    }
    if (best < neighbour) {
        return neighbour;
    }
    return best;
}

template <typename... Neighbours>
float filled_depth(float const* source, std::int64_t center, std::int64_t first, Neighbours... neighbours) {
    auto value = source[center];
    if (value != HOLE) {
        return value;
    }
    value = source[first];
    ((value = neighbour_maximum(value, source[neighbours])), ...);
    return value;
}

void store_nearer(float& stored, float value) {
    if (value == HOLE) {
        return;
    }
    if (value < stored) {
        stored = value;
    }
}
}

bool SoftwareOcclusionState::test_point(OcclusionVertex* vertex) const {
    auto const x = vertex->position.x;
    auto const y = vertex->position.y;
    auto const z = vertex->position.z;
    auto const w = vertex->position.w;
    auto const outcode = frustum_outcode(vertex->position);
    if (clip_plane_enabled) {
        auto const distance = plane_distance(matrices.clip_planes.back(), vertex->position);
        if (distance < 0) {
            vertex->outcode = outcode | FrustumOutcode::clip_plane;
            return false;
        }
    }
    if (outcode != FrustumOutcode{}) {
        vertex->outcode = outcode;
        return false;
    }
    auto const inverse = reciprocal_or_zero(w);
    auto const depth = clamp_to_unit_interval(z * inverse * 0.5f + 0.5f);
    vertex->depth = depth;
    auto const normalized_x = x * inverse;
    auto const normalized_y = y * inverse;
    auto const screen_x = buffer.half_size.x * normalized_x + buffer.half_size.x;
    auto const screen_y = buffer.half_size.y * normalized_y + buffer.half_size.y;
    auto const pixel_x = clamped_pixel(static_cast<std::int32_t>(screen_x), size.width - 1);
    auto const pixel_y = clamped_pixel(static_cast<std::int32_t>(screen_y), size.height - 1);
    vertex->pixel = {pixel_x, pixel_y};
    auto const stored = buffer.depth[pixel_x + size.width * pixel_y];
    if (depth <= stored) {
        return true;
    }
    vertex->outcode = FrustumOutcode{};
    return false;
}

void SoftwareOcclusionState::reset_spans() {
    auto const height = size.height;
    for (auto row = height; row >= 0; --row) {
        spans[row].frame = 0;
    }
}

void SoftwareOcclusionState::update_span(std::int32_t row, std::int32_t column, float depth) {
    auto& span = spans[row];
    if (span.frame != span_frame) {
        span.frame = span_frame;
        span.first_column = static_cast<std::int16_t>(column);
        span.last_column = static_cast<std::int16_t>(column);
        span.first_depth = depth;
        span.last_depth = depth;
        return;
    }
    if (column < span.first_column) {
        span.first_column = static_cast<std::int16_t>(column);
        span.first_depth = depth;
        return;
    }
    if (column > span.last_column) {
        span.last_column = static_cast<std::int16_t>(column);
        span.last_depth = depth;
        return;
    }
    if (column == span.first_column && depth < span.first_depth) {
        span.first_depth = depth;
    }
    if (column == span.last_column && depth < span.last_depth) {
        span.last_depth = depth;
    }
}

void SoftwareOcclusionState::scan_test_edge(OcclusionVertex const* first, OcclusionVertex const* second) {
    auto const descending = first->pixel[1] < second->pixel[1];
    auto const* top = descending ? first : second;
    auto const* bottom = descending ? second : first;
    auto const bottom_x = bottom->pixel[0];
    auto const bottom_y = bottom->pixel[1];
    auto const top_x = top->pixel[0];
    auto const top_y = top->pixel[1];
    if (top_y < span_first_row) {
        span_first_row = static_cast<std::int16_t>(top_y);
    }
    if (bottom_y > span_last_row) {
        span_last_row = static_cast<std::int16_t>(bottom_y);
    }
    if (bottom_x == top_x && bottom_y == top_y) {
        auto const depth = bottom->depth < top->depth ? bottom->depth : top->depth;
        update_span(bottom_y, bottom_x, depth);
        return;
    }
    auto const delta_x = bottom_x - top_x;
    if (bottom_y == top_y) {
        auto const* left = delta_x < 0 ? bottom : top;
        auto const* right = delta_x < 0 ? top : bottom;
        auto& span = spans[left->pixel[1]];
        if (span.frame != span_frame) {
            span.frame = span_frame;
            span.first_column = static_cast<std::int16_t>(left->pixel[0]);
            span.last_column = static_cast<std::int16_t>(right->pixel[0]);
            span.first_depth = left->depth;
            span.last_depth = right->depth;
            return;
        }
        if (left->pixel[0] < span.first_column) {
            span.first_column = static_cast<std::int16_t>(left->pixel[0]);
            span.first_depth = left->depth;
        } else if (left->pixel[0] == span.first_column && left->depth < span.first_depth) {
            span.first_depth = left->depth;
        }
        if (right->pixel[0] > span.last_column) {
            span.last_column = static_cast<std::int16_t>(right->pixel[0]);
            span.last_depth = right->depth;
            return;
        }
        if (right->pixel[0] == span.last_column && right->depth < span.last_depth) {
            span.last_depth = right->depth;
        }
        return;
    }
    auto const delta_y = bottom_y - top_y;
    auto const top_depth = top->depth;
    if (bottom_x == top_x) {
        if (bottom_y < top_y) {
            return;
        }
        auto const step = (bottom->depth - top_depth) * buffer.reciprocals[delta_y];
        auto accumulated = 0.0f;
        for (auto row = top_y; row <= bottom_y; ++row) {
            update_span(row, bottom_x, top_depth + accumulated);
            accumulated = step + accumulated;
        }
        return;
    }
    auto const absolute_delta_x = delta_x < 0 ? -delta_x : delta_x;
    if (absolute_delta_x > delta_y) {
        if (bottom_y < top_y) {
            return;
        }
        auto const reciprocal = buffer.reciprocals[delta_y];
        auto const step = (bottom->depth - top_depth) * reciprocal;
        auto const column_step = reciprocal * static_cast<float>(delta_x);
        auto const width = size.width;
        auto column_position = static_cast<float>(top_x) + 0.5f;
        auto accumulated = 0.0f;
        for (auto row = top_y; row <= bottom_y; ++row) {
            auto const depth = top_depth + accumulated;
            auto const truncated = static_cast<std::int32_t>(column_position);
            auto const limited = width > truncated ? truncated : width - 1;
            auto const column = truncated < 0 ? 0 : limited;
            update_span(row, column, depth);
            accumulated = step + accumulated;
            column_position = column_step + column_position;
        }
        return;
    }
    auto const doubled_delta_x = absolute_delta_x * 2;
    auto const doubled_delta_y = delta_y * 2;
    auto const step = (bottom->depth - top_depth) * buffer.reciprocals[delta_y];
    auto error = doubled_delta_x - delta_y;
    auto column = top_x;
    auto accumulated = 0.0f;
    if (delta_x > 0) {
        if (bottom_y < top_y) {
            return;
        }
        auto const last_column = size.width - 1;
        for (auto row = top_y; row <= bottom_y; ++row) {
            update_span(row, column, top_depth + accumulated);
            auto const correction = error < 0 ? 0 : doubled_delta_y;
            if (error >= 0 && column != last_column) {
                ++column;
            }
            error = error + doubled_delta_x - correction;
            accumulated = step + accumulated;
        }
        return;
    }
    if (bottom_y < top_y) {
        return;
    }
    for (auto row = top_y; row <= bottom_y; ++row) {
        update_span(row, column, top_depth + accumulated);
        auto const stepped = column == 0 ? 0 : column - 1;
        auto const correction = error < 0 ? 0 : doubled_delta_y;
        if (error >= 0) {
            column = stepped;
        }
        error = error + doubled_delta_x - correction;
        accumulated = step + accumulated;
    }
}

bool test_spans_generic(OcclusionSpanTest const* test) {
    auto row = static_cast<std::int64_t>(test->first_row);
    auto const last_row = static_cast<std::int64_t>(test->last_row);
    if (row > last_row) {
        return false;
    }
    auto const end_row = static_cast<std::int32_t>(static_cast<std::uint32_t>(test->last_row) + 1u);
    for (;;) {
        auto const& span = test->spans[row];
        auto const skipped = span.frame != test->frame || (!(span.first_depth <= span.farthest_depth) && !(span.last_depth <= span.farthest_depth));
        if (!skipped) {
            auto const extent = static_cast<std::int64_t>(span.last_column) - static_cast<std::int64_t>(span.first_column);
            auto count = static_cast<std::uint64_t>(extent + 1);
            if (static_cast<std::uint32_t>(count) != 0) {
                auto const step = (span.last_depth - span.first_depth) * test->reciprocals[extent + 1];
                auto const offset = static_cast<std::int32_t>(static_cast<std::uint32_t>(test->width) * static_cast<std::uint32_t>(row) +
                                                              static_cast<std::uint32_t>(static_cast<std::int32_t>(span.first_column)));
                auto const* pixel = test->depth + offset;
                if (count <= 1) {
                    count = 1;
                }
                auto accumulated = 0.0f;
                do {
                    if (span.first_depth + accumulated < *pixel) {
                        return true;
                    }
                    accumulated = step + accumulated;
                    ++pixel;
                    --count;
                } while (count != 0);
            }
        }
        ++row;
        if (static_cast<std::int32_t>(row) == end_row) {
            return false;
        }
    }
}

bool test_spans(OcclusionSpanTest const* test) {
    auto const last_row = test->last_row;
    if (test->first_row > last_row) {
        return false;
    }
    auto const* reciprocals = test->reciprocals + 1;
    auto const width = static_cast<std::int64_t>(test->width);
    for (std::int64_t row = test->first_row; static_cast<std::int32_t>(row) != last_row + 1; ++row) {
        auto const& span = test->spans[row];
        if (test->frame != span.frame) {
            continue;
        }
        auto const first_depth = span.first_depth;
        auto const last_depth = span.last_depth;
        if (!(first_depth <= span.farthest_depth) && !(last_depth <= span.farthest_depth)) {
            continue;
        }
        auto const last_column = static_cast<std::int32_t>(span.last_column);
        auto const first_column = static_cast<std::int64_t>(span.first_column);
        auto const extent = last_column - static_cast<std::int32_t>(first_column);
        auto const* const pixels = test->depth + (row * width + first_column);
        auto const step = (last_depth - first_depth) * reciprocals[extent];
        auto accumulated = 0.0f;
        for (std::int32_t column = 0; column <= extent; ++column) {
            if (pixels[column] - first_depth > accumulated) {
                return true;
            }
            accumulated = step + accumulated;
        }
    }
    return false;
}

bool SoftwareOcclusionState::test_scanned_polygon(std::int32_t count, OcclusionVertex* const* vertices) {
    span_first_row = static_cast<std::int16_t>(static_cast<std::uint16_t>(size.height) + 1);
    span_last_row = -1;
    if (count == 4) {
        scan_test_edge(vertices[0], vertices[1]);
        scan_test_edge(vertices[1], vertices[2]);
        scan_test_edge(vertices[2], vertices[3]);
        scan_test_edge(vertices[3], vertices[0]);
    } else {
        for (std::int32_t index = 0; index < count; ++index) {
            auto const next = index == count - 1 ? 0 : index + 1;
            scan_test_edge(vertices[index], vertices[next]);
        }
    }
    OcclusionSpanTest const test = {
        .depth = buffer.depth,
        .reciprocals = buffer.reciprocals,
        .spans = spans,
        .frame = span_frame,
        .width = size.width,
        .first_row = span_first_row,
        .last_row = span_last_row,
    };
    return span_test_function()(&test);
}

std::int32_t SoftwareOcclusionState::clip_polygon(std::int32_t count, OcclusionVertex* const* vertices, FrustumOutcode outcodes,
                                                  ClipOutputs& outputs,
                                                  OcclusionVertex* const*& clipped) {
    auto* created = work_vertices.clip_vertices.data();
    clip_vertex_end = created;
    auto const* plane = matrices.clip_planes.data();
    auto const* input = vertices;
    std::size_t output_index = 0;
    auto remaining_outcodes = static_cast<std::uint32_t>(outcodes);
    while (true) {
        if ((remaining_outcodes & 1) != 0) {
            if (count <= 0) {
                clip_vertex_end = created;
                return 0;
            }
            auto& output = outputs[output_index];
            std::int32_t intersections = 0;
            std::int32_t produced = 0;
            auto const* previous = input[count - 1];
            auto previous_position = previous->position;
            auto previous_distance = lane_sum_distance(*plane, previous_position);
            for (std::int32_t index = 0; index < count; ++index) {
                auto* current = input[index];
                auto const current_position = current->position;
                auto const current_distance = lane_sum_distance(*plane, current_position);
                if (current_distance >= 0) {
                    if (previous_distance >= 0) {
                        output[produced++] = current;
                    } else {
                        if (intersections > 1) {
                            return -1;
                        }
                        ++intersections;
                        auto const denominator = current_distance - previous_distance;
                        auto parameter = current_distance / denominator;
                        parameter = denominator != 0 ? parameter : 0.0f;
                        created->position = sum(current_position, scaled(difference(previous_position, current_position), parameter));
                        output[produced++] = created;
                        output[produced++] = current;
                        ++created;
                    }
                } else if (previous_distance >= 0) {
                    if (intersections > 1) {
                        return -1;
                    }
                    ++intersections;
                    auto const denominator = previous_distance - current_distance;
                    auto parameter = previous_distance / denominator;
                    parameter = denominator != 0 ? parameter : 0.0f;
                    created->position = sum(previous_position, scaled(difference(current_position, previous_position), parameter));
                    output[produced++] = created;
                    ++created;
                }
                previous_position = current_position;
                previous_distance = current_distance;
            }
            clip_vertex_end = created;
            if (produced < 3) {
                return 0;
            }
            if (produced >= 16) {
                fail_too_many_clip_vertices(produced);
            }
            count = produced;
            input = output.data();
            ++output_index;
        }
        auto const before = remaining_outcodes;
        remaining_outcodes >>= 1;
        ++plane;
        if (before <= 1) {
            break;
        }
    }
    clipped = input;
    return count;
}

bool SoftwareOcclusionState::test_polygon(OcclusionVertex* const* quad) {
    auto const first = quad[0]->outcode;
    auto const second = quad[1]->outcode;
    auto const third = quad[2]->outcode;
    auto const fourth = quad[3]->outcode;
    if ((fourth & (third & (second & first))) != FrustumOutcode{}) {
        return false;
    }
    auto const outcodes = fourth | (third | (second | first));
    auto* const* vertices = quad;
    std::int32_t count = 4;
    ClipOutputs outputs;
    OcclusionVertex* const* clipped = nullptr;
    if (outcodes != FrustumOutcode{}) {
        count = clip_polygon(4, quad, outcodes, outputs, clipped);
        if (count <= 0) {
            return false;
        }
        vertices = clipped;
        auto const half = buffer.half_size;
        auto const* depth = buffer.depth;
        auto const width = size.width;
        auto const last_x = size.width - 1;
        auto const last_y = size.height - 1;
        for (std::int32_t index = 0; index < count; ++index) {
            auto* vertex = vertices[index];
            auto const inverse = reciprocal_or_zero(vertex->position.w);
            auto const projected = inverse * vertex->position.z * 0.5f + 0.5f;
            auto const normalized_x = vertex->position.x * inverse;
            auto const normalized_y = vertex->position.y * inverse;
            auto const screen_x = half.x * normalized_x + half.x;
            auto const screen_y = half.y * normalized_y + half.y;
            auto const pixel_x = clamped_pixel(static_cast<std::int32_t>(screen_x), last_x);
            auto const pixel_y = clamped_pixel(static_cast<std::int32_t>(screen_y), last_y);
            vertex->pixel = {pixel_x, pixel_y};
            auto const clamped = clamp_to_unit_interval(projected);
            vertex->depth = clamped;
            if (clamped <= depth[pixel_y * width + pixel_x]) {
                return true;
            }
        }
    }
    ++span_frame;
    if (span_frame == 0) {
        span_frame = 1;
        reset_spans();
    }
    return test_scanned_polygon(count, vertices);
}

bool SoftwareOcclusionState::test_box_corners(OcclusionVertex* corners, std::array<FrustumOutcode, 8>& outcodes) {
    for (std::size_t index = 0; index < 8; ++index) {
        if (test_point(&corners[index])) {
            return true;
        }
        outcodes[index] = corners[index].outcode;
    }
    return false;
}

bool SoftwareOcclusionState::test_box(AxisAlignedBoundingBox const* box) {
    if (!buffer.has_depth) {
        return true;
    }
    auto const& matrix = matrices.view_projection;
    auto const margin = pixel_angular_size * distance_to(camera_position, box->center);
    auto const extent_x = box->half_extents.x + margin;
    auto const minimum_x = box->center.x - extent_x;
    auto const maximum_x = box->center.x + extent_x;
    auto const extent_y = box->half_extents.y + margin;
    auto const minimum_y = box->center.y - extent_y;
    auto const maximum_y = box->center.y + extent_y;
    auto const extent_z = box->half_extents.z + margin;
    auto const minimum_z = box->center.z - extent_z;
    auto const maximum_z = box->center.z + extent_z;
    auto const low_x = sum(matrix.columns[3], scaled(matrix.columns[0], minimum_x));
    auto const high_x = sum(matrix.columns[3], scaled(matrix.columns[0], maximum_x));
    auto const low_y = scaled(matrix.columns[1], minimum_y);
    auto const high_y = scaled(matrix.columns[1], maximum_y);
    auto const low_z = scaled(matrix.columns[2], minimum_z);
    auto const high_z = scaled(matrix.columns[2], maximum_z);
    auto* corners = work_vertices.box_corners.data();
    auto const low_low = sum(low_y, low_z);
    corners[0].position = sum(low_x, low_low);
    corners[1].position = sum(high_x, low_low);
    auto const high_low = sum(high_y, low_z);
    corners[2].position = sum(low_x, high_low);
    corners[3].position = sum(high_x, high_low);
    auto const low_high = sum(low_y, high_z);
    corners[4].position = sum(low_x, low_high);
    corners[5].position = sum(high_x, low_high);
    auto const high_high = sum(high_y, high_z);
    corners[6].position = sum(low_x, high_high);
    corners[7].position = sum(high_x, high_high);
    std::array<FrustumOutcode, 8> outcodes = {};
    if (test_box_corners(corners, outcodes)) {
        return true;
    }
    auto const common = outcodes[7] & (outcodes[6] & (outcodes[5] & (outcodes[4] & (outcodes[3] & (outcodes[2] & (outcodes[1] & outcodes[0]))))));
    if (common != FrustumOutcode{}) {
        return false;
    }
    auto const any = outcodes[7] | (outcodes[6] | (outcodes[5] | (outcodes[4] | (outcodes[3] | (outcodes[2] | (outcodes[1] | outcodes[0]))))));
    if (has_flag(any, FrustumOutcode::near_plane)) {
        return true;
    }
    auto const offset_x = camera_position.x - box->center.x;
    if (offset_x > box->half_extents.x) {
        std::array const face = {&corners[7], &corners[5], &corners[1], &corners[3]};
        if (test_polygon(face.data())) {
            return true;
        }
    } else if (offset_x < -box->half_extents.x) {
        std::array const face = {&corners[2], &corners[0], &corners[4], &corners[6]};
        if (test_polygon(face.data())) {
            return true;
        }
    }
    auto const offset_y = camera_position.y - box->center.y;
    if (offset_y > box->half_extents.y) {
        std::array const face = {&corners[2], &corners[6], &corners[7], &corners[3]};
        if (test_polygon(face.data())) {
            return true;
        }
    } else if (offset_y < -box->half_extents.y) {
        std::array const face = {&corners[4], &corners[0], &corners[1], &corners[5]};
        if (test_polygon(face.data())) {
            return true;
        }
    }
    auto const offset_z = camera_position.z - box->center.z;
    if (offset_z > box->half_extents.z) {
        std::array const face = {&corners[6], &corners[4], &corners[5], &corners[7]};
        return test_polygon(face.data());
    }
    if (offset_z < -box->half_extents.z) {
        std::array const face = {&corners[3], &corners[1], &corners[0], &corners[2]};
        return test_polygon(face.data());
    }
    return false;
}

bool SoftwareOcclusionState::test_oriented_box(OrientedBoundingBox const* box) {
    if (!buffer.has_depth) {
        return true;
    }
    auto* corners = work_vertices.box_corners.data();
    auto const& matrix = matrices.view_projection;
    auto const margin = pixel_angular_size * distance_to(camera_position, box->center);
    auto const extent_x = box->half_extents.x + margin;
    auto const extent_y = margin + box->half_extents.y;
    auto const extent_z = margin + box->half_extents.z;
    Vector3<float> const axis_x = {.x = extent_x * box->axes[0].x, .y = extent_x * box->axes[0].y, .z = extent_x * box->axes[0].z};
    Vector3<float> const axis_y = {.x = extent_y * box->axes[1].x, .y = extent_y * box->axes[1].y, .z = extent_y * box->axes[1].z};
    Vector3<float> const axis_z = {.x = extent_z * box->axes[2].x, .y = extent_z * box->axes[2].y, .z = extent_z * box->axes[2].z};
    auto const transformed = [&](Vector3<float> const& point) {
        auto const partial = sum(scaled(matrix.columns[0], point.x), scaled(matrix.columns[1], point.y));
        return sum(partial, scaled(matrix.columns[2], point.z));
    };
    auto const low_x = sum(matrix.columns[3], transformed(box->center - axis_x));
    auto const high_x = sum(matrix.columns[3], transformed(box->center + axis_x));
    auto const rising = transformed(axis_y + axis_z);
    auto const falling = transformed(axis_y - axis_z);
    corners[0].position = difference(low_x, rising);
    corners[1].position = difference(high_x, rising);
    corners[2].position = sum(low_x, falling);
    corners[3].position = sum(high_x, falling);
    corners[4].position = difference(low_x, falling);
    corners[5].position = difference(high_x, falling);
    corners[6].position = sum(low_x, rising);
    corners[7].position = sum(high_x, rising);
    std::array<FrustumOutcode, 8> outcodes = {};
    if (test_box_corners(corners, outcodes)) {
        return true;
    }
    auto const common = outcodes[7] & (outcodes[6] & (outcodes[5] & (outcodes[4] & (outcodes[3] & (outcodes[2] & (outcodes[1] & outcodes[0]))))));
    if (common != FrustumOutcode{}) {
        return false;
    }
    auto const any = outcodes[7] | (outcodes[6] | (outcodes[5] | (outcodes[4] | (outcodes[3] | (outcodes[2] | (outcodes[1] | outcodes[0]))))));
    if (has_flag(any, FrustumOutcode::near_plane)) {
        return true;
    }
    auto const offset = camera_position - box->center;
    if (dot(offset, box->axes[0]) >= 0) {
        std::array const face = {&corners[7], &corners[5], &corners[1], &corners[3]};
        if (test_polygon(face.data())) {
            return true;
        }
    } else {
        std::array const face = {&corners[2], &corners[0], &corners[4], &corners[6]};
        if (test_polygon(face.data())) {
            return true;
        }
    }
    if (dot(offset, box->axes[1]) >= 0) {
        std::array const face = {&corners[2], &corners[6], &corners[7], &corners[3]};
        if (test_polygon(face.data())) {
            return true;
        }
    } else {
        std::array const face = {&corners[4], &corners[0], &corners[1], &corners[5]};
        if (test_polygon(face.data())) {
            return true;
        }
    }
    if (dot(offset, box->axes[2]) >= 0) {
        std::array const face = {&corners[6], &corners[4], &corners[5], &corners[7]};
        return test_polygon(face.data());
    }
    std::array const face = {&corners[3], &corners[1], &corners[0], &corners[2]};
    return test_polygon(face.data());
}

void SoftwareOcclusionState::scan_draw_edge(OcclusionVertex const* first, OcclusionVertex const* second) {
    if (first->pixel[1] == second->pixel[1]) {
        return;
    }
    auto const descending = first->pixel[1] < second->pixel[1];
    auto const* bottom = descending ? second : first;
    auto const* top = descending ? first : second;
    auto const bottom_x = bottom->pixel[0];
    auto const bottom_y = bottom->pixel[1];
    auto const top_x = top->pixel[0];
    auto const top_y = top->pixel[1];
    auto const top_depth = top->depth;
    if (top_y < span_first_row) {
        span_first_row = static_cast<std::int16_t>(top_y);
    }
    auto const delta_y = bottom_y - top_y;
    if (bottom_y > span_last_row) {
        span_last_row = static_cast<std::int16_t>(bottom_y);
    }
    auto const depth_difference = bottom->depth - top_depth;
    auto const frame = span_frame;
    auto const extend = [&](OcclusionSpan& span, std::int32_t column, float depth) {
        if (span.frame != frame) {
            span.frame = frame;
            span.first_column = static_cast<std::int16_t>(column);
            span.last_column = static_cast<std::int16_t>(column);
            span.first_depth = depth;
            span.last_depth = depth;
            return;
        }
        if (column < span.first_column) {
            span.first_column = static_cast<std::int16_t>(column);
            span.first_depth = depth;
            return;
        }
        if (column > span.last_column) {
            span.last_column = static_cast<std::int16_t>(column);
            span.last_depth = depth;
        }
    };
    if (bottom_x == top_x) {
        if (bottom_y <= top_y) {
            return;
        }
        auto const step = depth_difference * buffer.reciprocals[delta_y];
        auto accumulated = 0.0f;
        for (auto row = top_y; row != bottom_y; ++row) {
            extend(spans[row], bottom_x, top_depth + accumulated);
            accumulated = step + accumulated;
        }
        return;
    }
    auto const delta_x = bottom_x - top_x;
    auto const column_step = delta_x >= 1 ? 1 : -1;
    auto const absolute_delta_x = delta_x < 0 ? -delta_x : delta_x;
    if (bottom_y <= top_y) {
        return;
    }
    auto const doubled_delta_x = absolute_delta_x * 2;
    auto const step = depth_difference * buffer.reciprocals[delta_y];
    auto const doubled_delta_y = delta_y * 2;
    auto error = doubled_delta_x - delta_y;
    auto column = top_x;
    auto accumulated = 0.0f;
    for (auto row = top_y; row != bottom_y; ++row) {
        extend(spans[row], column, top_depth + accumulated);
        if (error >= 0) {
            do {
                column += column_step;
                error -= doubled_delta_y;
            } while (error >= 0);
        }
        error += doubled_delta_x;
        accumulated = step + accumulated;
    }
}

bool SoftwareOcclusionState::draw_scanned_polygon(std::int32_t count, OcclusionVertex* const* vertices) {
    ++drawn_polygon_count;
    span_first_row = static_cast<std::int16_t>(static_cast<std::uint16_t>(size.height) + 1);
    span_last_row = -1;
    for (std::int32_t index = 0; index < count; ++index) {
        auto const next = index == count - 1 ? 0 : index + 1;
        scan_draw_edge(vertices[index], vertices[next]);
    }
    if (span_last_row > span_first_row) {
        if (buffer.needs_clear) {
            depth_fill_function()(buffer.depth_byte_count / 16, buffer.depth, FLT_MAX);
            depth_fill_function()(buffer.depth_byte_count / 16, buffer.reprojected_depth, HOLE);
            buffer.needs_clear = false;
            auto const height = size.height;
            if (height != -1) {
                for (std::int64_t row = 0; row <= static_cast<std::int64_t>(height); ++row) {
                    spans[row].farthest_depth = 1.0f;
                }
            }
        }
        buffer.has_depth = true;
    }
    if (span_first_row >= span_last_row) {
        return false;
    }
    auto written = false;
    auto const width = static_cast<std::int64_t>(size.width);
    auto const last_row = static_cast<std::int64_t>(span_last_row);
    for (auto row = static_cast<std::int64_t>(span_first_row); row != last_row; ++row) {
        auto const& span = spans[row];
        auto const first_column = span.first_column > 0 ? static_cast<std::int32_t>(span.first_column) : 0;
        auto const end_column = static_cast<std::int32_t>(width) < span.last_column ? static_cast<std::int32_t>(width) : span.last_column;
        auto const extent = end_column - first_column;
        if (extent < 1) {
            continue;
        }
        auto const first_depth = span.first_depth;
        auto const step = (span.last_depth - first_depth) * buffer.reciprocals[static_cast<std::uint32_t>(extent)];
        auto* pixel = buffer.depth + (row * width + static_cast<std::uint16_t>(first_column));
        auto accumulated = 0.0f;
        for (auto remaining = static_cast<std::uint32_t>(first_column - end_column); remaining != 0; ++remaining) {
            auto const depth = first_depth + accumulated;
            if (depth < *pixel) {
                *pixel = depth;
                written = true;
            }
            ++pixel;
            accumulated = step + accumulated;
        }
    }
    return written;
}

template <std::int32_t corner_count>
bool SoftwareOcclusionState::draw_polygon(OcclusionVertex* const* vertices) {
    auto common = vertices[0]->outcode;
    auto any = vertices[0]->outcode;
    for (std::int32_t index = 1; index < corner_count; ++index) {
        common = vertices[index]->outcode & common;
        any = vertices[index]->outcode | any;
    }
    if (common != FrustumOutcode{}) {
        return false;
    }
    auto* const* drawn = vertices;
    std::int32_t count = corner_count;
    ClipOutputs outputs;
    OcclusionVertex* const* clipped = nullptr;
    if (any != FrustumOutcode{}) {
        count = clip_polygon(corner_count, vertices, any, outputs, clipped);
        if (count <= 0) {
            return false;
        }
        drawn = clipped;
        auto const half = buffer.half_size;
        auto const limit = size;
        auto const nudge = 0.01f;
        auto const depth_bias = 1.00002f;
        for (std::int32_t index = 0; index < count; ++index) {
            auto* vertex = drawn[index];
            auto const inverse = reciprocal_or_zero(vertex->position.w);
            auto const projected = inverse * vertex->position.z * 0.5f + 0.5f;
            auto const normalized_x = vertex->position.x * inverse;
            auto const normalized_y = vertex->position.y * inverse;
            auto const screen_x = half.x * normalized_x + half.x;
            auto const screen_y = half.y * normalized_y + half.y;
            auto const nudged_x = screen_x + nudge;
            auto const nudged_y = screen_y + nudge;
            auto const pixel_x = clamped_pixel(static_cast<std::int32_t>(nudged_x), limit.width);
            auto const pixel_y = clamped_pixel(static_cast<std::int32_t>(nudged_y), limit.height);
            auto const biased = projected * depth_bias;
            vertex->pixel = {pixel_x, pixel_y};
            vertex->depth = clamp_to_unit_interval(biased);
        }
    }
    if (culls_faces) {
        auto area = 0.0f;
        for (std::int32_t index = 0; index < count; ++index) {
            auto const next = index == count - 1 ? 0 : index + 1;
            auto const first_x = static_cast<float>(drawn[index]->pixel[0]);
            auto const first_y = static_cast<float>(drawn[index]->pixel[1]);
            auto const second_x = static_cast<float>(drawn[next]->pixel[0]);
            auto const second_y = static_cast<float>(drawn[next]->pixel[1]);
            auto const term = first_x * second_y + -first_y * second_x;
            area = area + term;
        }
        auto const front = area > 0;
        if (culled_orientation == front) {
            return false;
        }
    }
    ++span_frame;
    if (span_frame == 0) {
        span_frame = 1;
        reset_spans();
    }
    return draw_scanned_polygon(count, drawn);
}

template bool SoftwareOcclusionState::draw_polygon<3>(OcclusionVertex* const* vertices);
template bool SoftwareOcclusionState::draw_polygon<4>(OcclusionVertex* const* vertices);

void SoftwareOcclusionState::set_transforms(Matrix4x4<float> const* projection, Matrix4x3rm<float> const* view, Matrix4x3rm<float> const* camera,
                                            bool zero_to_one_depth, Vector4<float> const* frustum_tangents) {
    auto& combined = matrices.view_projection;
    Matrix4x4<float> view_matrix;
    convert_to_matrix4x4(*view, view_matrix);
    multiply_matrix4x4_dispatched(*projection, view_matrix, combined);
    if (zero_to_one_depth) {
        for (auto& column : combined.columns) {
            column.z = column.z * 2.0f - column.w;
        }
    }
    camera_position = {.x = camera->rows[0][3], .y = camera->rows[1][3], .z = camera->rows[2][3]};
    pixel_angular_size = 0;
    if (size.height < 1 || size.width < 1) {
        return;
    }
    auto const vertical = (frustum_tangents->z + frustum_tangents->w) / static_cast<float>(size.height);
    auto const horizontal = (frustum_tangents->x + frustum_tangents->y) / static_cast<float>(size.width);
    pixel_angular_size = vertical < horizontal ? horizontal : vertical;
}

void SoftwareOcclusionState::render_occluder(OccluderMesh const* mesh, GameObject const* object) {
    if (object != nullptr && !test_oriented_box(&object->bounding_box)) {
        return;
    }
    auto const quad_count = static_cast<std::uint64_t>(mesh->quads.size());
    auto const triangle_count = static_cast<std::uint64_t>(mesh->triangles.size());
    submitted_polygon_count = quad_count + submitted_polygon_count + triangle_count;
    auto* matrix = &matrices.view_projection;
    if (object != nullptr) {
        Matrix4x4<float> world;
        convert_to_matrix4x4(object->world, world);
        auto& projected = matrices.object_projection;
        multiply_matrix4x4_dispatched(*matrix, world, projected);
        matrix = &projected;
    }
    auto count = mesh->vertex_count;
    if (count > transformed_vertex_capacity) {
        grow_transformed_vertices(count);
    }
    auto* vertices = transformed_vertices;
    transform_positions_function()(count, matrix, mesh->positions, vertices);
    auto const clips = clip_plane_enabled;
    auto const half = buffer.half_size;
    while (count != 0) {
        --count;
        auto& vertex = vertices[count];
        auto const position = vertex.position;
        auto outcode = frustum_outcode(position);
        if (clips && plane_distance(matrices.clip_planes.back(), position) < 0) {
            vertex.outcode = outcode | FrustumOutcode::clip_plane;
            continue;
        }
        if (outcode != FrustumOutcode{}) {
            vertex.outcode = outcode;
            continue;
        }
        auto const inverse = reciprocal_or_zero(position.w);
        vertex.depth = clamp_to_unit_interval(position.z * inverse * 0.5f + 0.5f);
        auto const normalized_x = position.x * inverse;
        auto const normalized_y = position.y * inverse;
        auto const screen_x = half.x * normalized_x + half.x;
        auto const screen_y = half.y * normalized_y + half.y;
        vertex.pixel = {clamped_pixel(static_cast<std::int32_t>(screen_x), size.width),
                        clamped_pixel(static_cast<std::int32_t>(screen_y), size.height)};
        vertex.outcode = outcode;
    }
    for (auto const& quad : mesh->quads) {
        std::array const corners = {&vertices[quad.indices[0]], &vertices[quad.indices[1]], &vertices[quad.indices[2]], &vertices[quad.indices[3]]};
        culls_faces = !quad.double_sided;
        draw_polygon<4>(corners.data());
    }
    for (auto const& triangle : mesh->triangles) {
        std::array const corners = {&vertices[triangle.indices[0]], &vertices[triangle.indices[1]], &vertices[triangle.indices[2]]};
        culls_faces = !triangle.double_sided;
        draw_polygon<3>(corners.data());
    }
}

void SoftwareOcclusionState::clear_object_lists() {
    object_lists[0].clear();
    object_lists[1].clear();
    object_lists[2].clear();
    ASSERT(object_lists[3].empty());
    object_lists[3].clear();
}

void SoftwareOcclusionState::submit(ViewState const* view, std::uint32_t mask, float const* coverage_depth, Sizei const* coverage_depth_size,
                                    Sizei const* target_size, Matrix4x3rm<float> const* inverse_view, Matrix4x3rm<float> const* near_inverse_view,
                                    float near_depth, bool reflection_requested, ViewState const* reflection_view, bool secondary_requested,
                                    ViewState const* secondary_view, bool occluders_requested) {
    views[0].assign(*view);
    view_mask = mask;
    frame_number = static_cast<std::uint32_t>(engine::frame_number());
    renders_occluders = occluders_requested;
    view_progress[0] = ViewProgress::submitted;
    if (coverage_depth != nullptr) {
        coverage = coverage_depth;
        coverage_size = *coverage_depth_size;
        coverage_target_size = *target_size;
        coverage_near_depth = near_depth;
        Matrix4x4<float> converted;
        convert_to_matrix4x4(*inverse_view, converted);
        matrices.coverage_inverse_view = converted;
        convert_to_matrix4x4(*near_inverse_view, converted);
        matrices.coverage_near_inverse_view = converted;
    } else {
        coverage = nullptr;
        coverage_size = {};
        coverage_near_depth = 0;
        coverage_target_size = {};
    }
    renders_reflection_view = reflection_requested;
    if (reflection_requested) {
        views[1].assign(*reflection_view);
    }
    view_progress[2] = reflection_requested ? ViewProgress::pending : ViewProgress::ready;
    renders_secondary_view = secondary_requested;
    if (secondary_requested) {
        views[2].assign(*secondary_view);
    }
    view_progress[1] = secondary_requested ? ViewProgress::pending : ViewProgress::ready;
    view_progress[3] = ViewProgress::pending;
    wake_event.signal();
}

void fill_depth_generic(std::size_t block_count, float* destination, float value) {
    for (std::size_t index = 0; index < block_count * 4; ++index) {
        destination[index] = value;
    }
}

void transform_positions_generic(std::size_t count, Matrix4x4<float> const* matrix, Vector4<float> const* positions, OcclusionVertex* destination) {
    auto const& columns = matrix->columns;
    auto* vertex = destination;
    for (auto const* position = positions; position != positions + count; ++position) {
        auto const x = position->x;
        auto const y = position->y;
        auto const z = position->z;
        auto const w = position->w;
        auto const transformed_x = columns[3].x * w + (columns[2].x * z + (columns[0].x * x + y * columns[1].x));
        auto const transformed_y = columns[3].y * w + (columns[2].y * z + (columns[0].y * x + y * columns[1].y));
        auto const transformed_z = columns[3].z * w + (columns[2].z * z + (columns[0].z * x + y * columns[1].z));
        auto const transformed_w = columns[3].w * w + (columns[2].w * z + (columns[0].w * x + y * columns[1].w));
        vertex->position.x = transformed_x;
        vertex->position.y = transformed_y;
        vertex->position.z = transformed_z;
        vertex->position.w = transformed_w;
        ++vertex;
    }
}

void fill_depth(std::size_t block_count, float* destination, float value) {
    for (std::size_t index = 0; index < block_count * 4; ++index) {
        destination[index] = value;
    }
    std::atomic_thread_fence(std::memory_order_seq_cst);
}

void transform_positions(std::size_t count, Matrix4x4<float> const* matrix, Vector4<float> const* positions, OcclusionVertex* destination) {
    auto const columns = matrix->columns;
    for (std::size_t index = 0; index != count; ++index) {
        auto const position = positions[index];
        auto const first = columns[0] * position.x;
        auto const second = columns[1] * position.y;
        auto const third = columns[2] * position.z;
        auto const fourth = columns[3] * position.w;
        auto const partial = first + second;
        auto const sum = third + partial;
        destination[index].position = fourth + sum;
    }
}

OcclusionRowRange SoftwareOcclusionBuffer::claim_candidate_rows(std::int32_t first_row, std::int32_t end_row, std::int32_t source_height) const {
    auto const height = size.height;
    auto const source = static_cast<float>(source_height);
    auto const first_fraction = static_cast<float>(first_row) / source;
    auto const end_fraction = static_cast<float>(end_row) / source;
    auto const rows = static_cast<float>(height);
    auto const rounding_down = -0.49999988f;
    auto const first_scaled = first_fraction * rows;
    auto const first_rounded = first_scaled + (!(first_scaled >= 0) ? rounding_down : 0.5f);
    auto const first = static_cast<std::int32_t>(first_rounded);
    auto const end_scaled = end_fraction * rows;
    auto const end_rounded = end_scaled + (!(end_scaled >= 0) ? rounding_down : 0.5f);
    auto const end = static_cast<std::int32_t>(end_rounded);
    auto const limited_first = first < height - 1 ? first : height - 1;
    auto const clamped_first = first > 0 ? limited_first : 0;
    auto const limited_end = end < height ? end : height;
    auto const clamped_end = clamped_first + 1 < end ? limited_end : clamped_first + 1;
    return {.first = clamped_first, .end = clamped_end};
}

void SoftwareOcclusionBuffer::claim_rows(std::int32_t first_row, std::int32_t end_row, std::int32_t source_height, OcclusionFillTeam* team) {
    if (first_row == 0 && end_row == source_height) {
        team->first_row = 0;
        team->end_row = size.height;
        return;
    }
    auto const candidates = claim_candidate_rows(first_row, end_row, source_height);
    claim_lock.lock();
    auto claimed_first = -1;
    auto claimed_end = -1;
    for (auto row = candidates.first; row < candidates.end; ++row) {
        if (claimed_rows[row] != 0) {
            continue;
        }
        claimed_rows[row] = 1;
        claimed_first = row;
        claimed_end = row + 1;
        while (claimed_end < candidates.end && claimed_rows[claimed_end] == 0) {
            claimed_rows[claimed_end] = 1;
            ++claimed_end;
        }
        break;
    }
    claim_lock.unlock();
    team->first_row = claimed_first;
    team->end_row = claimed_end;
}

namespace {
void run_parallel_rows(ParallelThreads const& threads, std::int32_t first, std::int32_t end, std::int32_t chunk, bool chunked, ParallelRangeBody const& body) {
    ParallelOptions const options = {.thread_count = static_cast<std::int32_t>(threads.count), .priority = threads.priority};
    if (chunked) {
        options.parallel_for_chunked(first, end, chunk, body);
    } else {
        options.parallel_for(first, end, body);
    }
}
}

void SoftwareOcclusionBuffer::fill_from_coverage_buffer(float const* coverage, Sizei const& coverage_size, Sizei const& target_size,
                                                        ViewState const& view, Matrix4x4<float> const& view_projection,
                                                        Matrix4x4<float> const& inverse_projection,
                                                        Matrix4x4<float> const& near_inverse_projection, float near_depth) {
    auto const width = size.width;
    auto const height = size.height;
    ASSERT(width == target_size.width && height == target_size.height);
    auto const source_width = coverage_size.width;
    auto const source_height = coverage_size.height;
    gui::Rect const viewport = {.x = 0, .y = 0, .width = source_width, .height = source_height};
    gui::Size const source_size = {.width = source_width, .height = source_height};
    std::array<Vector4<float>, 3> unprojection = {};
    auto const* projection = has_flag(view.flags, ViewStateFlag::orthographic) ? &view.projection : nullptr;
    compute_viewport_unprojection(false, &viewport, &source_size, projection, &view.tangents,
                                  &view.sample_offset.x, unprojection);
    alignas(16) std::array<Matrix4x4<float>, 2> reprojections;
    concatenate_matrix4x4_dispatched(view_projection, inverse_projection, reprojections[0]);
    concatenate_matrix4x4_dispatched(view_projection, near_inverse_projection, reprojections[1]);
    ParallelThreads threads = {.count = fill_thread_count, .priority = default_parallel_priority()};
    auto const rows_per_thread = static_cast<std::uint64_t>(std::ceil(static_cast<double>(source_height) / static_cast<double>(threads.count)));
    auto const wide = static_cast<std::uint64_t>(static_cast<std::int64_t>(source_width));
    auto const total = static_cast<std::uint64_t>(static_cast<std::int64_t>(source_height)) * wide;
    auto const spread = rows_per_thread * wide;
    auto const limited = spread < total ? spread : total;
    auto const needed = spread > wide ? limited : wide;
    for (std::size_t index = 0; index < fill_thread_count; ++index) {
        auto& samples = fill_teams[index].samples;
        samples.clear();
        samples.reserve(needed);
    }
    std::ranges::fill(claimed_rows, 0);
    auto const reprojection_grain_value =
        static_cast<std::int32_t>(std::ceil(static_cast<float>(source_height) / (static_cast<float>(fill_thread_count) * 10.0f)));
    auto const reprojection_grain = reprojection_grain_value > 1 ? reprojection_grain_value : 1;
    CoverageReprojection const reprojection = {
        .source_width = source_width,
        .coverage = coverage,
        .unprojection = &unprojection,
        .reprojections = &reprojections,
        .source_height = source_height,
        .near_depth = near_depth,
        .buffer = this,
    };
    run_parallel_rows(threads, 0, source_height, reprojection_grain, dispatches_with_priority,
                      [&reprojection](std::int32_t first_row, std::int32_t end_row) { reprojection.run(first_row, end_row); });
    for (std::size_t index = 0; index < fill_thread_count; ++index) {
        auto const& samples = fill_teams[index].samples;
        for (auto const& sample : samples) {
            auto& stored = reprojected_depth[sample.index];
            if (sample.depth > stored) {
                stored = sample.depth;
            }
        }
    }
    if (width - 2 < 0 || height <= 1) {
        has_depth = true;
        return;
    }
    auto const* source = reprojected_depth;
    auto* destination = depth;
    auto const columns = static_cast<std::int64_t>(width);
    auto const rows = static_cast<std::int64_t>(height);
    auto const last_column = columns - 1;
    store_nearer(destination[0], filled_depth(source, 0, 1, columns, columns + 1));
    for (std::int64_t column = 1; column < last_column; ++column) {
        store_nearer(destination[column],
                     filled_depth(source, column, column - 1, column + 1, columns + column - 1, columns + column, columns + column + 1));
    }
    store_nearer(destination[last_column], filled_depth(source, last_column, columns - 2, 2 * columns - 2, 2 * columns - 1));
    for (std::int64_t row = 1; row < rows - 1; ++row) {
        auto const center = row * columns;
        store_nearer(destination[center],
                     filled_depth(source, center, center - columns, center - columns + 1, center + 1, center + columns, center + columns + 1));
    }
    threads.count = hole_fill_thread_count;
    auto const hole_grain_value =
        static_cast<std::int32_t>(std::ceil(static_cast<float>(height - 2) / (static_cast<float>(hole_fill_thread_count) * 8.0f)));
    auto const hole_grain = hole_grain_value > 1 ? hole_grain_value : 1;
    CoverageHoleFill const hole_fill = {.width = width, .hole = HOLE, .source = source, .destination = destination};
    run_parallel_rows(threads, 1, height - 1, hole_grain, dispatches_with_priority,
                      [&hole_fill](std::int32_t first_row, std::int32_t end_row) { hole_fill.run(first_row, end_row); });
    for (std::int64_t row = 1; row < rows - 1; ++row) {
        auto const center = row * columns + last_column;
        store_nearer(destination[center],
                     filled_depth(source, center, center - columns, center - columns - 1, center - 1, center + columns - 1, center + columns));
    }
    auto const bottom = (rows - 1) * columns;
    store_nearer(destination[bottom], filled_depth(source, bottom, bottom - columns, bottom - columns + 1, bottom + 1));
    for (std::int64_t column = 1; column < last_column; ++column) {
        auto const center = bottom + column;
        destination[center] =
            filled_depth(source, center, center - 1, center + 1, center - columns - 1, center - columns, center - columns + 1);
    }
    auto const corner = bottom + last_column;
    store_nearer(destination[corner], filled_depth(source, corner, corner - columns, corner - columns - 1, corner - 1));
    has_depth = true;
}

void CoverageReprojection::run(std::int32_t first_row, std::int32_t end_row) const {
    auto const first = first_row;
    auto const end = end_row;
    auto* buffer = this->buffer;
    auto const& far_reprojection = (*reprojections)[0];
    auto const& near_reprojection = (*reprojections)[1];
    auto const team_index = static_cast<std::uint32_t>(parallel_thread_index());
    ASSERT(team_index < 15);
    auto& team = buffer->fill_teams[team_index];
    buffer->claim_rows(first, end, source_height, &team);
    if (first >= end) {
        return;
    }
    auto const width = source_width;
    if (width < 1) {
        return;
    }
    auto const* coverage = this->coverage + static_cast<std::int64_t>(width * first);
    auto const& unprojection = *this->unprojection;
    auto const near_offset = 0.15f;
    auto const near_scale = 1.002f;
    auto const far_offset = 0.08f;
    auto const far_scale = 1.001f;
    auto const minimum_w = 0x1p-22f;
    for (auto row = first; row != end; ++row) {
        auto const center_y = static_cast<float>(row) + 0.5f;
        for (std::int32_t column = 0; column != width; ++column) {
            auto const center_x = static_cast<float>(column) + 0.5f;
            auto const sample = *coverage++;
            auto const near_depth = this->near_depth;
            auto const is_near = near_depth > sample;
            auto const& reprojection = is_near ? near_reprojection : far_reprojection;
            auto const near_biased = sample * near_scale + near_offset;
            auto const far_biased = sample * far_scale + far_offset;
            auto const depth = sample < near_depth ? near_biased : far_biased;
            auto const partial_x = center_x * unprojection[0].x + unprojection[1].x;
            auto const scaled_x = partial_x * depth + unprojection[2].x;
            auto const view_x = center_x * unprojection[0].z + scaled_x;
            auto const partial_y = center_y * unprojection[0].y + unprojection[1].y;
            auto const scaled_y = partial_y * depth + unprojection[2].y;
            auto const view_y = center_y * unprojection[0].w + scaled_y;
            auto const view_z = -depth;
            auto const along_x = scaled(reprojection.columns[0], view_x);
            auto const along_y = scaled(reprojection.columns[1], view_y);
            auto const planar = sum(along_x, along_y);
            auto const along_z = scaled(reprojection.columns[2], view_z);
            auto const spatial = sum(along_z, planar);
            auto const clip = sum(reprojection.columns[3], spatial);
            auto const negative_w = -clip.w;
            if (!(clip.w >= minimum_w && clip.x >= negative_w && clip.w >= clip.x && clip.y >= negative_w && clip.y <= clip.w &&
                  clip.z >= negative_w)) {
                continue;
            }
            auto const inverse = 1.0f / clip.w;
            auto const normalized_x = clip.x * inverse;
            auto const screen_x = normalized_x * buffer->half_size.x + buffer->half_size.x;
            auto const normalized_y = clip.y * inverse;
            auto const screen_y = normalized_y * buffer->half_size.y + buffer->half_size.y;
            auto const target_width = buffer->size.width;
            auto const truncated_x = static_cast<std::int32_t>(screen_x);
            auto const limited_x = target_width > truncated_x ? truncated_x : target_width - 1;
            auto const pixel_x = truncated_x < 0 ? 0 : limited_x;
            auto pixel_y = static_cast<std::int32_t>(screen_y);
            if (pixel_y < 0) {
                pixel_y = 0;
            } else {
                auto const target_height = buffer->size.height;
                pixel_y = target_height > pixel_y ? pixel_y : target_height - 1;
            }
            auto const projected = clip.z * inverse * 0.5f + 0.5f;
            auto const index = static_cast<std::uint32_t>(pixel_y * target_width + pixel_x);
            if (pixel_y >= team.first_row && pixel_y < team.end_row) {
                auto& stored = buffer->reprojected_depth[index];
                if (projected > stored) {
                    stored = projected;
                }
                continue;
            }
            if (team.samples.size() < team.samples.capacity()) {
                team.samples.push_back({.index = index, .depth = projected});
            }
        }
    }
}

void CoverageHoleFill::run(std::int32_t first_row, std::int32_t end_row) const {
    auto const first = static_cast<std::int64_t>(first_row);
    auto const end = static_cast<std::int64_t>(end_row);
    if (first >= end) {
        return;
    }
    auto const width = static_cast<std::int64_t>(this->width);
    if (width < 3) {
        return;
    }
    auto const* source = this->source;
    auto* destination = this->destination;
    for (auto row = first; row != end; ++row) {
        auto const* above = source + (row - 1) * width;
        auto const* center = source + row * width;
        auto const* below = source + (row + 1) * width;
        for (std::int64_t column = 1; column != width - 1; ++column) {
            auto value = center[column];
            if (value == hole) {
                value = above[column - 1];
                value = neighbour_maximum(value, above[column]);
                value = neighbour_maximum(value, above[column + 1]);
                value = neighbour_maximum(value, center[column - 1]);
                value = neighbour_maximum(value, center[column + 1]);
                value = neighbour_maximum(value, below[column - 1]);
                value = neighbour_maximum(value, below[column]);
                value = neighbour_maximum(value, below[column + 1]);
            }
            if (value == hole) {
                continue;
            }
            auto& stored = destination[row * width + column];
            if (value < stored) {
                stored = value;
            }
        }
    }
}
}

namespace engine {
namespace {
constexpr std::int32_t LARGEST_BUFFER_EXTENT = 0x7ffe;
constexpr std::uint32_t SECONDARY_CLIP_PLANE_INDEX = 6;
constexpr std::size_t MAIN_VIEW_READY = 0;
constexpr std::size_t SECONDARY_VIEW_READY = 1;
constexpr std::size_t REFLECTION_VIEW_READY = 2;
constexpr std::size_t ALL_VIEWS_READY = 3;
constexpr std::size_t PENDING_OBJECTS = 3;

std::uint32_t vertex_alignment() {
    auto const reported = System::processor_information(ProcessorInformation::cache_line_size);
    if ((reported & 0xffff000fu) == 0 && reported != 0) {
        return reported;
    }
    return 16;
}

std::uint32_t span_alignment() {
    auto const reported = System::processor_information(ProcessorInformation::cache_line_size);
    return reported - 1 < 0xffff ? reported : 0x80;
}

std::int32_t scaled_buffer_extent(std::int32_t extent, float scale) {
    auto const scaled = static_cast<float>(extent) * scale;
    auto const rounded = static_cast<std::int32_t>(scaled + (scaled >= 0 ? 0.5f : -0.49999988f));
    return std::max(std::min(rounded, 0x400), 1);
}

template <typename Element>
void release_aligned(Element*& memory) {
    aligned_element_count(memory);
    free_aligned_elements(memory);
    memory = nullptr;
}

template <typename Element>
Element* allocate_aligned(std::uint32_t alignment, std::size_t count) {
    return static_cast<Element*>(allocate_aligned_elements(alignment & 0xffff, sizeof(Element), count));
}

Vector4<float> plane_vector(Plane<float> const& plane) {
    return {.x = plane.normal.x, .y = plane.normal.y, .z = plane.normal.z, .w = plane.offset};
}
}


SoftwareOcclusionBuffer::SoftwareOcclusionBuffer() {
    for (auto& team : fill_teams) {
        team.first_row = -1;
        team.end_row = -1;
    }
    needs_clear = true;
    auto const processors = static_cast<std::int32_t>(System::processor_information(ProcessorInformation::logical_processor_count));
    auto const workers = processors - 1;
    fill_thread_count = static_cast<std::uint16_t>(processors > 2 ? std::min(workers, 15) : 1);
    hole_fill_thread_count = static_cast<std::uint16_t>(processors > 2 ? std::min(workers, 0xffff) : 1);
    dispatches_with_priority = default_dispatches_with_priority;
}

SoftwareOcclusionBuffer::~SoftwareOcclusionBuffer() {
    if (depth != nullptr) {
        free_aligned_elements(depth);
        depth = nullptr;
        depth_byte_capacity = 0;
    }
    if (reprojected_depth != nullptr) {
        free_aligned_elements(reprojected_depth);
        reprojected_depth = nullptr;
    }
    if (reciprocals != nullptr) {
        free_aligned_elements(reciprocals);
        reciprocals = nullptr;
        reciprocal_count = 0;
    }
}

void SoftwareOcclusionBuffer::resize(Sizei const* requested_size) {
    auto const alignment = vertex_alignment();
    ASSERT(alignment % 16 == 0);
    auto const width = std::max(std::min(requested_size->width, LARGEST_BUFFER_EXTENT), 1);
    auto const height = std::max(std::min(requested_size->height, LARGEST_BUFFER_EXTENT), 1);
    if (width == size.width && height == size.height) {
        return;
    }
    auto const bytes = static_cast<std::uint64_t>(height * width) * sizeof(float);
    auto const remainder = bytes & 0xc;
    depth_byte_count = (remainder != 0 ? 16 - remainder : 0) + bytes;
    if (depth_byte_count > depth_byte_capacity) {
        if (depth != nullptr) {
            free_aligned_elements(depth);
            depth = nullptr;
        }
        depth = static_cast<float*>(allocate_aligned_elements(alignment & 0xffff, depth_byte_count, 1));
        depth_byte_capacity = depth_byte_count;
        if (reprojected_depth != nullptr) {
            free_aligned_elements(reprojected_depth);
            reprojected_depth = nullptr;
        }
        reprojected_depth = static_cast<float*>(allocate_aligned_elements(alignment & 0xffff, depth_byte_count, 1));
    }
    auto const needed_reciprocals = static_cast<std::size_t>(std::max(static_cast<std::uint32_t>(width + 1), static_cast<std::uint32_t>(height + 1)));
    if (reciprocal_count < needed_reciprocals) {
        reciprocal_count = needed_reciprocals;
        if (reciprocals != nullptr) {
            free_aligned_elements(reciprocals);
            reciprocals = nullptr;
        }
        reciprocals = static_cast<float*>(allocate_aligned_elements(alignment & 0xffff, needed_reciprocals, sizeof(float)));
        reciprocals[0] = 0;
        for (std::size_t index = 1; index < needed_reciprocals; ++index) {
            reciprocals[index] = static_cast<float>(1.0 / static_cast<double>(index));
        }
    }
    half_size = {.x = static_cast<float>(width) * 0.5f, .y = static_cast<float>(height) * 0.5f};
    size = {.width = width, .height = height};
    has_depth = false;
    needs_clear = true;
    claimed_rows.assign(static_cast<std::uint32_t>(height), 0);
}

void SoftwareOcclusionState::grow_transformed_vertices(std::size_t count) {
    if (transformed_vertices != nullptr) {
        release_aligned(transformed_vertices);
    }
    auto const alignment = vertex_alignment();
    ASSERT(alignment % 16 == 0);
    transformed_vertices = count != 0 ? allocate_aligned<OcclusionVertex>(alignment, count) : nullptr;
    transformed_vertex_capacity = count;
}

void SoftwareOcclusionState::resize(Sizei const* requested_size) {
    buffer.resize(requested_size);
    if (buffer.size.width == size.width && buffer.size.height == size.height) {
        return;
    }
    size = buffer.size;
    auto const needed_spans = static_cast<std::size_t>(static_cast<std::int64_t>(size.height) + 1);
    if (span_capacity < needed_spans) {
        span_capacity = needed_spans;
        if (spans != nullptr) {
            release_aligned(spans);
        }
        spans = allocate_aligned<OcclusionSpan>(span_alignment(), needed_spans);
    }
    span_frame = 0;
    reset_spans();
}

void SoftwareOcclusionState::clear_depth() {
    depth_fill_function()(buffer.depth_byte_count / 16, buffer.depth, FLT_MAX);
    depth_fill_function()(buffer.depth_byte_count / 16, buffer.reprojected_depth, HOLE);
    buffer.has_depth = false;
    buffer.needs_clear = false;
    for (std::int32_t row = 0; row != size.height + 1; ++row) {
        spans[row].farthest_depth = 1.0f;
    }
}

void SoftwareOcclusionState::collect_view_objects(Octree const* scene, Octree const* secondary_with_objects, ViewState const& view) {
    if (auto const slot = view.extra_data_slot(); slot != -1) {
        auto lock = lock_entity_extra_data_slot(static_cast<std::uint32_t>(slot));
        visibility_slot = std::exchange(lock.index, -1);
    }
    scene->root->collect_occlusion_objects(&view, view.active_plane_mask, this);
    if (secondary_with_objects != nullptr) {
        auto const clipped = view.clipped(true);
        secondary_with_objects->root->collect_occlusion_objects(&clipped, clipped.active_plane_mask, this);
    }
    if (visibility_slot >= 0) {
        unlock_entity_extra_data_slot(&visibility_slot);
    }
}

void SoftwareOcclusionState::run() {
    auto const zero_to_one_depth = depth_range_zero_to_one();
    for (;;) {
        if (fatal_shutdown_started() != 0) {
            wait_for_sound_frame();
        }
        wake_event.wait();
        if (view_progress[MAIN_VIEW_READY] != ViewProgress::submitted) {
            if (view_progress[MAIN_VIEW_READY] != ViewProgress::pending) {
                throw_runtime_exception("SOB: internal error");
            }
            return;
        }
        auto target = coverage_target_size;
        if (coverage == nullptr) {
            target = {.width = scaled_buffer_extent(views[0].viewport.width, buffer_scale),
                      .height = scaled_buffer_extent(views[0].viewport.height, buffer_scale)};
        }
        if (target.width > LARGEST_BUFFER_EXTENT || target.height > LARGEST_BUFFER_EXTENT) {
            throw_runtime_exception("SOB: buffer too large");
        }
        resize(&target);
        set_transforms(&views[0].secondary_projection, &views[0].view, &views[0].camera, zero_to_one_depth, &views[0].secondary_tangents);
        buffer.has_depth = false;
        clear_object_lists();
        if (coverage != nullptr) {
            if (buffer.needs_clear) {
                clear_depth();
            }
            buffer.fill_from_coverage_buffer(coverage, coverage_size, coverage_target_size, views[0], matrices.view_projection,
                                             matrices.coverage_inverse_view, matrices.coverage_near_inverse_view, coverage_near_depth);
        }
        if (renders_occluders) {
            auto const mask = view_mask;
            if (views[0].has_plane(SECONDARY_CLIP_PLANE_INDEX)) {
                auto const plane = plane_vector(views[0].clip_planes.planes[SECONDARY_CLIP_PLANE_INDEX]);
                Matrix4x4<float> inverse;
                invert_matrix4x4_dispatched(matrices.view_projection, inverse);
                Matrix4x4<float> transposed;
                transpose_matrix4x4(inverse, transposed);
                matrices.clip_planes.back() = transposed * plane;
                clip_plane_enabled = true;
            }
            auto access = access_occluders();
            for (auto const& occluder : *access.occluders) {
                if ((occluder.mesh->view_mask & mask) == 0) {
                    continue;
                }
                render_occluder(occluder.mesh, occluder.object.get());
            }
            access.submitted_polygon_count = submitted_polygon_count;
            access.drawn_polygon_count = drawn_polygon_count;
            submitted_polygon_count = 0;
            drawn_polygon_count = 0;
            clip_plane_enabled = false;
            release_occluders(&access);
        }
        if (buffer.has_depth && size.width != 0 && size.height != 0) {
            auto const row_width = static_cast<std::int64_t>(size.width);
            for (std::int64_t row = 0; row < static_cast<std::int64_t>(size.height); ++row) {
                auto const* const row_depth = buffer.depth + row * row_width;
                auto farthest_in_row = row_depth[0];
                for (std::int64_t column = 1; column < row_width; ++column) {
                    farthest_in_row = row_depth[column] > farthest_in_row ? row_depth[column] : farthest_in_row;
                }
                spans[row].farthest_depth = farthest_in_row;
            }
        }
        auto test_box_visible = false;
        if (renders_reflection_view || renders_secondary_view) {
            lock_occlusion_test_boxes();
            for (auto const& entry : occlusion_test_boxes()) {
                if (entry.enabled == 0) {
                    continue;
                }
                std::uint32_t plane_mask = 0x3f;
                if (!views[0].intersects_axis_aligned_box(entry.box, plane_mask)) {
                    continue;
                }
                if (test_box(&entry.box)) {
                    test_box_visible = true;
                    break;
                }
            }
            unlock_occlusion_test_boxes();
        }
        auto const* const scene = scene_octree().get();
        auto const* const secondary = secondary_octree().get();
        auto const* const secondary_with_objects = secondary != nullptr && secondary->has_objects() ? secondary : nullptr;
        if (renders_reflection_view && test_box_visible) {
            std::swap(object_lists[0], object_lists[PENDING_OBJECTS]);
            set_transforms(&views[1].projection, &views[1].view, &views[1].camera, zero_to_one_depth, &views[1].secondary_tangents);
            collect_view_objects(scene, secondary_with_objects, views[1]);
            std::swap(object_lists[PENDING_OBJECTS], object_lists[0]);
            view_progress[REFLECTION_VIEW_READY] = ViewProgress::ready;
            view_ready_semaphores[REFLECTION_VIEW_READY].post();
        } else if (renders_reflection_view) {
            view_progress[REFLECTION_VIEW_READY] = ViewProgress::ready;
            view_ready_semaphores[REFLECTION_VIEW_READY].post();
        }
        if (renders_secondary_view && test_box_visible) {
            std::swap(object_lists[1], object_lists[PENDING_OBJECTS]);
            set_transforms(&views[2].projection, &views[2].view, &views[2].camera, zero_to_one_depth, &views[2].secondary_tangents);
            auto const saved_orientation = culled_orientation;
            culled_orientation = has_flag(views[2].flags, ViewStateFlag::mirrored);
            collect_view_objects(scene, secondary_with_objects, views[2]);
            std::swap(object_lists[PENDING_OBJECTS], object_lists[1]);
            view_progress[SECONDARY_VIEW_READY] = ViewProgress::ready;
            view_ready_semaphores[SECONDARY_VIEW_READY].post();
            culled_orientation = saved_orientation;
        } else if (renders_secondary_view) {
            view_progress[SECONDARY_VIEW_READY] = ViewProgress::ready;
            view_ready_semaphores[SECONDARY_VIEW_READY].post();
        }
        if (test_box_visible) {
            set_transforms(&views[0].projection, &views[0].view, &views[0].camera, zero_to_one_depth, &views[0].secondary_tangents);
        }
        std::swap(object_lists[2], object_lists[PENDING_OBJECTS]);
        collect_view_objects(scene, secondary_with_objects, views[0]);
        std::swap(object_lists[PENDING_OBJECTS], object_lists[2]);
        view_progress[ALL_VIEWS_READY] = ViewProgress::ready;
        view_progress[MAIN_VIEW_READY] = ViewProgress::ready;
        view_ready_semaphores[MAIN_VIEW_READY].post();
        if (buffer.has_depth || buffer.needs_clear) {
            clear_depth();
        }
    }
}

SoftwareOcclusionState::SoftwareOcclusionState() {
    visibility_slot = -1;
    spans = nullptr;
    span_capacity = 0;
    submitted_polygon_count = 0;
    drawn_polygon_count = 0;
    buffer_scale = 1;
    size = {};
    pixel_angular_size = 0;
    transformed_vertices = nullptr;
    transformed_vertex_capacity = 0;
    std::array<Vector4<float>, 7> const default_clip_planes = {{
        {.x = 1, .y = 0, .z = 0, .w = 1},
        {.x = -1, .y = 0, .z = 0, .w = 1},
        {.x = 0, .y = 1, .z = 0, .w = 1},
        {.x = 0, .y = 0, .z = 1, .w = 1},
        {.x = 0, .y = -1, .z = 0, .w = 1},
        {.x = 0, .y = 0, .z = -1, .w = 1},
        {.x = 0, .y = 0, .z = 0, .w = 0},
    }};
    matrices.clip_planes = default_clip_planes;
    Matrix4x4<float> const identity = {.columns = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}}};
    matrices.view_projection = identity;
    matrices.coverage_inverse_view = identity;
    matrices.coverage_near_inverse_view = identity;
    camera_position = {};
    culled_orientation = false;
    culls_faces = true;
    clip_plane_enabled = false;
    view_index = 2;
    renders_secondary_view = false;
    renders_reflection_view = false;
    renders_occluders = false;
    coverage = nullptr;
    coverage_size = {};
    coverage_target_size = {};
    coverage_near_depth = 0;
    std::atomic_ref{view_progress[SECONDARY_VIEW_READY]}.store(ViewProgress::ready, std::memory_order_release);
    std::atomic_ref{view_progress[REFLECTION_VIEW_READY]}.store(ViewProgress::ready, std::memory_order_release);
    std::atomic_ref{view_progress[ALL_VIEWS_READY]}.store(ViewProgress::ready, std::memory_order_release);
    Sizei const initial_size = {.width = 1, .height = 1};
    resize(&initial_size);
    frame_number = 0;
    std::atomic_ref{view_progress[MAIN_VIEW_READY]}.store(ViewProgress::pending, std::memory_order_release);
    thread = std::make_unique<Thread>(std::bind(&SoftwareOcclusionState::run, this));
    thread->set_priority(ThreadPriority::low);
    thread->start();
}

SoftwareOcclusionState::~SoftwareOcclusionState() {
    std::atomic_ref{view_progress[MAIN_VIEW_READY]}.store(ViewProgress::pending, std::memory_order_release);
    wake_event.signal();
    if (thread != nullptr) {
        thread->join();
        thread.reset();
    }
    if (spans != nullptr) {
        release_aligned(spans);
        span_capacity = 0;
    }
    if (transformed_vertices != nullptr) {
        release_aligned(transformed_vertices);
        transformed_vertex_capacity = 0;
    }
}

void SoftwareOcclusionState::render_visible(ViewState const* view) const {
    auto const& visible = object_lists[std::min<std::size_t>(view_index, 2)];
    auto const layers = view->render_layers();
    for (auto const& entry : visible) {
        if ((entry.object->render_layers & layers) == 0) {
            continue;
        }
        const_cast<GameObject*>(entry.object)->render(view, entry.level_of_detail);
    }
}

namespace {

GameObject* occluder_owner(OccluderMesh const* mesh, GameObject* object) {
    auto const* const identifier = mesh->source_identifier;
    if (identifier == nullptr) {
        return nullptr;
    }
    auto* const moving = dynamic_cast<MovingObject*>(object);
    if (moving == nullptr) {
        return nullptr;
    }
    if (moving->identifier() == identifier) {
        return object;
    }
    auto const count = static_cast<std::uint32_t>(moving->children.size());
    if (static_cast<std::int32_t>(count) < 1) {
        return nullptr;
    }
    for (std::uint32_t index = 0; index != count; ++index) {
        auto* const child = moving->children[index].get();
        if (child->identifier() == identifier) {
            return child;
        }
    }
    return nullptr;
}
}

OccluderInstance::OccluderInstance(OccluderMesh const* occluder_mesh, GameObject* occluder_object)
    : mesh(occluder_mesh), object(IntrusivePointer<GameObject const>::retained(occluder_object)) {}

void swap_occluder_instances(OccluderInstance* first, OccluderInstance* second) {
    std::swap(first->mesh, second->mesh);
    std::swap(first->object, second->object);
}

void register_occluder(OccluderInstance const* instance) {
    auto& lock = occluders_lock();
    lock.lock();
    auto& occluders = registered_occluders();
    try {
        occluders.push_back(*instance);
    } catch (...) {
        lock.unlock();
        throw;
    }
    lock.unlock();
}

void unregister_occluder(OccluderInstance const* instance) {
    auto& lock = occluders_lock();
    lock.lock();
    auto& occluders = registered_occluders();
    while (!occluders.empty()) {
        auto found = occluders.begin();
        while (found != occluders.end() && (found->mesh != instance->mesh || found->object != instance->object)) {
            ++found;
        }
        if (found == occluders.end()) {
            break;
        }
        auto* const last = &occluders.back();
        if (last != &*found) {
            swap_occluder_instances(last, &*found);
        }
        occluders.pop_back();
    }
    lock.unlock();
}

OccluderMesh::~OccluderMesh() {
    if (positions != nullptr) {
        aligned_element_count(positions);
        free_aligned_elements(const_cast<Vector4<float>*>(positions));
        positions = nullptr;
    }
}

void OccluderMeshList::clear() {
    meshes.clear();
}

void OccluderMeshList::register_object(GameObject* object) {
    for (auto& mesh : meshes) {
        auto* const owner = object != nullptr ? occluder_owner(&mesh, object) : nullptr;
        OccluderInstance const instance(&mesh, owner != nullptr ? owner : object);
        register_occluder(&instance);
    }
}

void OccluderMeshList::unregister_object(GameObject* object) {
    for (auto& mesh : meshes) {
        auto* const owner = object != nullptr ? occluder_owner(&mesh, object) : nullptr;
        OccluderInstance const instance(&mesh, owner != nullptr ? owner : object);
        unregister_occluder(&instance);
    }
}

void compute_viewport_unprojection(bool flipped, gui::Rect const* viewport, gui::Size const* size, Matrix4x4<float> const* projection,
                                   Vector4<float> const* tangents, float const* depth_scale, std::span<Vector4<float>, 3> result) {
    if (projection != nullptr) {
        auto const width = static_cast<float>(viewport->width);
        auto const horizontal_scale = 2.0f / width / projection->columns[0].x;
        auto const center_x = width * 0.5f + static_cast<float>(viewport->x);
        auto const height = static_cast<float>(viewport->height);
        std::int32_t offset_y = viewport->y;
        auto vertical_numerator = 2.0f;
        if (flipped) {
            offset_y = size->height - (viewport->height + viewport->y);
            vertical_numerator = -2.0f;
        }
        auto const vertical_scale = vertical_numerator / height / projection->columns[1].y;
        auto const offset = static_cast<float>(offset_y);
        result[0].x = 0.0f;
        result[0].y = 0.0f;
        result[0].z = horizontal_scale;
        result[0].w = vertical_scale;
        result[1].x = 0.0f;
        result[1].y = 0.0f;
        result[1].z = -1.0f;
        result[1].w = 0.0f;
        result[2].x = horizontal_scale * -center_x;
        result[2].y = vertical_scale * (-(height * 0.5f) - offset);
        result[2].z = 0.0f;
        result[2].w = 1.0f;
        return;
    }
    auto const tangent_left = tangents->x;
    auto const tangent_top = tangents->w;
    auto const horizontal = static_cast<double>(tangents->x + tangents->y) / static_cast<double>(viewport->width);
    auto const vertical = static_cast<double>(tangents->w + tangents->z) / static_cast<double>(viewport->height);
    result[0].x = static_cast<float>(horizontal);
    result[0].z = 0.0f;
    result[0].w = 0.0f;
    double offset_x = 0.0;
    if (depth_scale[0] == 0.0f) {
        offset_x = static_cast<double>(-viewport->x);
    } else {
        auto const scaled = depth_scale[0] * static_cast<float>(viewport->width);
        offset_x = static_cast<double>(-(scaled * 0.5f) - static_cast<float>(viewport->x));
    }
    result[1].x = static_cast<float>(offset_x * horizontal - static_cast<double>(tangent_left));
    result[1].z = -1.0f;
    result[1].w = 0.0f;
    result[2].x = 0.0f;
    result[2].y = 0.0f;
    result[2].z = 0.0f;
    result[2].w = 1.0f;
    auto const vertical_scale = static_cast<float>(vertical);
    double offset_y = 0.0;
    if (flipped) {
        result[0].y = -vertical_scale;
        if (depth_scale[1] == 0.0f) {
            offset_y = static_cast<double>(size->height - viewport->y);
        } else {
            auto const scaled = depth_scale[1] * static_cast<float>(viewport->height);
            offset_y = static_cast<double>(static_cast<float>(size->height) - (scaled * 0.5f + static_cast<float>(viewport->y)));
        }
    } else {
        result[0].y = vertical_scale;
        if (depth_scale[1] == 0.0f) {
            offset_y = static_cast<double>(-viewport->y);
        } else {
            auto const scaled = depth_scale[1] * static_cast<float>(viewport->height);
            offset_y = static_cast<double>(-(scaled * 0.5f) - static_cast<float>(viewport->y));
        }
    }
    result[1].y = static_cast<float>(offset_y * vertical - static_cast<double>(tangent_top));
}

SpanTestFunction span_test_function() {
    return span_test_implementation;
}

DepthFillFunction depth_fill_function() {
    return depth_fill_implementation;
}

TransformPositionsFunction transform_positions_function() {
    return transform_positions_implementation;
}

void fail_too_many_clip_vertices(std::int32_t count) {
    log_at_level(LogLevel::detail)("Internal Error: Too many clip verts: %d\n", count);
    std::_Exit(-1);
}

ThreadPriority default_parallel_priority() {
    return parallel_priority();
}
}
