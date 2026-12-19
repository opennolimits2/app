#include "nolimits/element.hpp"

#include "engine/allege.hpp"
#include "engine/matrix.hpp"
#include "engine/scalar_math.hpp"
#include "engine/vector.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/park.hpp"
#include "nolimits/track_tools.hpp"
#include "nolimits/track_vertex.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
void track_attach_frame(CustomTrack const* track, engine::Matrix4x3rm<double>& frame) {
    if (track != nullptr) {
        auto const count = static_cast<std::int32_t>(track->vertices.size());
        if (count >= 2) {
            if (track->closed_circuit != 0) {
                track->matrix_at(TrackTrace::heartline, track->upper_step_coord(), true, frame);
                return;
            }
            auto const size = track->vertices.size();
            auto const last_index = static_cast<std::uint32_t>(count - 1);
            ASSERT_VECTOR_INDEX(last_index, size);
            auto const previous_index = static_cast<std::uint32_t>(count - 2);
            ASSERT_VECTOR_INDEX(previous_index, size);
            auto const* const last_vertex = track->vertices[last_index].get();
            auto const* const previous_vertex = track->vertices[previous_index].get();
            auto const* const end_roll = track->end_roll_point.get();
            engine::Vector3<double> const direction = {.x = last_vertex->position.x - previous_vertex->position.x,
                                                     .y = last_vertex->position.y - previous_vertex->position.y,
                                                     .z = last_vertex->position.z - previous_vertex->position.z};
            frame_from_direction(end_roll->vertical, direction, frame, engine::radians(end_roll->angle_in_degrees));
            frame.rows[0][3] = last_vertex->position.x;
            frame.rows[1][3] = last_vertex->position.y;
            frame.rows[2][3] = last_vertex->position.z;
            return;
        }
        if (count == 1) {
            ASSERT(!track->vertices.empty());
            auto const* const vertex = track->vertices.front().get();
            frame.rows[0] = {1.0, 0.0, 0.0, vertex->position.x};
            frame.rows[1] = {0.0, 1.0, 0.0, vertex->position.y};
            frame.rows[2] = {0.0, 0.0, 1.0, vertex->position.z};
            return;
        }
    }
    frame.rows[0] = {1.0, 0.0, 0.0, 0.0};
    frame.rows[1] = {0.0, 1.0, 0.0, 0.0};
    frame.rows[2] = {0.0, 0.0, 1.0, 0.0};
}
}
