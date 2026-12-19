#include "nolimits/element_draft.hpp"

#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/element.hpp"
#include "nolimits/element_vertex.hpp"
#include "nolimits/park.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_tools.hpp"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <utility>

namespace nolimits {
void ElementDraft::transform_vertices(engine::Matrix4x3rm<double> const& matrix) {
    for (auto& vertex : vertices) {
        auto const position = matrix.transform_point(vertex.spatial_position());
        vertex.position.x = position.x;
        vertex.position.y = position.y;
        vertex.position.z = position.z;
    }
}

void ElementDraft::transform_roll_frames(engine::Matrix4x3rm<double> const& matrix) {
    for (auto& roll : roll_frames) {
        roll.frame = matrix * roll.frame;
    }
}

void ElementDraft::reverse_draft() {
    auto* const first = vertices.data();
    auto* const last = first + vertices.size();
    if (first != last && last - 1 > first) {
        auto* front = first;
        auto* back = last - 1;
        do {
            std::swap(front->position, back->position);
            std::swap(front->strict, back->strict);
            ++front;
            --back;
        } while (front < back);
    }
    if (!vertices.empty()) {
        auto const origin = vertices.front().spatial_position();
        for (auto& vertex : vertices) {
            vertex.position.x = vertex.position.x - origin.x;
            vertex.position.y = vertex.position.y - origin.y;
            vertex.position.z = vertex.position.z - origin.z;
        }
    }
    std::reverse(roll_frames.begin(), roll_frames.end());
    auto minimum_fraction = static_cast<double>(FLT_MAX);
    auto heading_x = 0.0;
    auto heading_z = 1.0;
    for (auto& roll : roll_frames) {
        roll.fraction = 1.0 - roll.fraction;
        roll.frame.rotate_locally_around_y(0x1.921fb6p1);
        if (roll.fraction < minimum_fraction) {
            heading_x = roll.frame.rows[0][2];
            heading_z = roll.frame.rows[2][2];
            minimum_fraction = roll.fraction;
        }
    }
    engine::Matrix4x3rm<double> rotation;
    rotation.set_rotation_around_y(std::atan2(-heading_x, heading_z));
    transform_vertices(rotation);
    transform_roll_frames(rotation);
}

void ElementDraft::transform_element_draft(bool mirror, engine::Matrix4x3rm<double> const& placement, bool full_orientation, bool reverse,
                                           double scale) {
    if (scale != 1.0) {
        for (auto& vertex : vertices) {
            vertex.position.x = vertex.position.x * scale;
            vertex.position.y = vertex.position.y * scale;
            vertex.position.z = vertex.position.z * scale;
        }
    }
    if (reverse) {
        reverse_draft();
    }
    if (mirror) {
        for (auto& vertex : vertices) {
            vertex.position.x = -vertex.position.x;
        }
        for (auto& roll : roll_frames) {
            engine::Vector3<double> direction = {.x = -roll.frame.rows[0][2], .y = -roll.frame.rows[1][2], .z = -roll.frame.rows[2][2]};
            auto const roll_angle_value = roll_angle(roll.frame, VerticalTolerance::degrees_45);
            direction.x = -direction.x;
            frame_from_direction(roll_angle_value.vertical, direction, roll.frame, -roll_angle_value.angle);
        }
    }
    if (full_orientation) {
        transform_vertices(placement);
        engine::Matrix4x3rm<double> rotation;
        rotation.rows[0] = {placement.rows[0][0], placement.rows[0][1], placement.rows[0][2], 0.0};
        rotation.rows[1] = {placement.rows[1][0], placement.rows[1][1], placement.rows[1][2], 0.0};
        rotation.rows[2] = {placement.rows[2][0], placement.rows[2][1], placement.rows[2][2], 0.0};
        transform_roll_frames(rotation);
        return;
    }
    engine::Matrix4x3rm<double> rotation;
    rotation.set_rotation_around_y(-std::atan2(-placement.rows[0][2], placement.rows[2][2]));
    transform_vertices(rotation);
    transform_roll_frames(rotation);
    for (auto& vertex : vertices) {
        vertex.position.x = placement.rows[0][3] + vertex.position.x;
        vertex.position.y = placement.rows[1][3] + vertex.position.y;
        vertex.position.z = placement.rows[2][3] + vertex.position.z;
    }
}
}
