#include "nolimits/segment_mesh.hpp"

#include "engine/graph_tools.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/track_distance.hpp"
#include "nolimits/wood_magic.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {

namespace {

constexpr auto RAIL_OFFSET = 0x1.381d7dbf487fcp-5;
constexpr auto INITIAL_DISTANCE = 0.15;
constexpr auto EMIT_DISTANCE = 0.3;

struct RunBatch {
    SegmentQuadBatch batch;

    RunBatch(engine::JobState* job_state, CoasterIntern* intern, PathTable* table, Track const* track, SteelCatwalkSurface surface,
             CoasterStyleSettings const* settings, std::uint64_t color, bool reflective)
        : batch(job_state, intern, table, track, surface, settings, color, color, reflective, 10, false) {}
};

struct RunSide {
    engine::Vector3<float> previous;
    double horizontal_distance = INITIAL_DISTANCE;
    double vertical_distance = INITIAL_DISTANCE;
};

void advance_side(RunSide& side, SegmentQuadBatch& batch, std::int32_t index, double remaining, engine::Vector3<float> const& first,
                  engine::Vector3<float> const& second, engine::Vector3<float> const& middle) {
    if (index != 0 && remaining > 0.105) {
        auto const delta_x = side.previous.x - middle.x;
        auto const delta_z = side.previous.z - middle.z;
        side.horizontal_distance += static_cast<double>(std::sqrt(delta_x * delta_x + delta_z * delta_z));
        auto emit = side.horizontal_distance > EMIT_DISTANCE;
        if (!emit) {
            auto const delta_y = side.previous.y - middle.y;
            side.vertical_distance += static_cast<double>(std::sqrt(delta_y * delta_y));
            emit = side.vertical_distance > EMIT_DISTANCE;
        }
        if (emit) {
            side.vertical_distance = 0;
            batch.append_ribbon_quad(&first, &second, 0.3f);
            side.horizontal_distance = 0;
        }
    }
    side.previous = middle;
}

}

void build_catwalk_frame_run(engine::JobState* job_state, CoasterIntern* intern, PathTable* table, Track const* track,
                             CoasterStyleSettings* settings, std::uint64_t color, bool reflective,
                             std::vector<engine::Matrix4x3rm<float>>* frames, CatwalkParameters const* catwalk, bool left_active, bool right_active,
                             bool transparent) {
    auto const surface = transparent ? SteelCatwalkSurface::catwalk_a : SteelCatwalkSurface::catwalk_floor;
    auto const batch_color = color & 0xffffffffull;
    RunBatch left_run(job_state, intern, table, track, surface, settings, batch_color, reflective);
    RunBatch right_run(job_state, intern, table, track, surface, settings, batch_color, reflective);
    auto const left_enabled = left_active && catwalk->left_steel_catwalk;
    auto const right_enabled = right_active && catwalk->right_steel_catwalk;
    auto total_length = 0.0;
    auto const frame_count = static_cast<std::int64_t>(frames->size());
    if (frame_count >= 2) {
        auto previous_x = (*frames)[0].rows[0][3];
        auto previous_y = (*frames)[0].rows[1][3];
        auto previous_z = (*frames)[0].rows[2][3];
        for (std::int64_t index = 1; index < frame_count; ++index) {
            auto const current_x = (*frames)[index].rows[0][3];
            auto const current_y = (*frames)[index].rows[1][3];
            auto const current_z = (*frames)[index].rows[2][3];
            auto const delta_x = current_x - previous_x;
            auto const delta_y = current_y - previous_y;
            auto const delta_z = current_z - previous_z;
            total_length += static_cast<double>(std::sqrt(delta_x * delta_x + delta_y * delta_y + delta_z * delta_z));
            previous_x = current_x;
            previous_y = current_y;
            previous_z = current_z;
        }
    }
    auto const frame_along_frames = [&path_frames = *frames](engine::Matrix4x3rm<float>& result, double distance) {
        auto const frame_total = path_frames.size();
        if (frame_total == 1) {
            result = path_frames[0];
            return;
        }
        if (frame_total == 0) {
            result.rows = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}}};
            return;
        }
        if (distance <= 0) {
            result = path_frames[0];
            return;
        }
        auto travelled = 0.0;
        auto previous = engine::to_translation(path_frames[0]);
        for (std::size_t frame_index = 1; frame_index < frame_total; ++frame_index) {
            auto const current = engine::to_translation(path_frames[frame_index]);
            auto const step = engine::length(current - previous);
            auto const step_length = static_cast<double>(step);
            auto const reached = travelled + step_length;
            if (reached >= distance) {
                if (!(step >= 0x1p-22f)) {
                    result = path_frames[frame_index];
                    return;
                }
                auto const fraction = (distance - travelled) / step_length;
                auto const limited = fraction > 0 ? std::fmin(fraction, 1.0) : 0.0;
                engine::GraphTools::slerp_frames(result, path_frames[frame_index - 1], path_frames[frame_index], static_cast<float>(limited));
                return;
            }
            travelled = reached;
            previous = current;
        }
        result = path_frames[frame_total - 1];
    };
    auto const count = segment_count(SegmentRounding::nearest, total_length, 0.03);
    RunSide left_side;
    RunSide right_side;
    auto const negative_flange_thickness = -0.0254f;
    for (std::int32_t index = 0; index <= count; ++index) {
        auto const position = segment_boundary_position(index, count, total_length, total_length, 0.0, total_length);
        engine::Matrix4x3rm<float> frame;
        frame_along_frames(frame, position);
        auto const remaining = total_length - position;
        auto const pitch = std::atan2(-frame.rows[1][2], std::sqrt(frame.rows[0][2] * frame.rows[0][2] + frame.rows[2][2] * frame.rows[2][2]));
        auto const magnitude = std::fabs(pitch);
        auto const clamped = magnitude < engine::radians(45.0f) ? magnitude : engine::radians(45.0f);
        auto const tilt = pitch > 0 || pitch < 0 ? clamped : 0.0f;
        auto const step_y = static_cast<float>(catwalk->step_y);
        auto const scaled = static_cast<float>(0.127 / static_cast<double>(std::cos(tilt)));
        auto const tangent = std::tan(tilt) * -0.15f;
        auto const widened = scaled + tangent;
        auto const lifted = negative_flange_thickness * 0.5f + widened;
        auto const rise = engine::propagating_maximum(lifted, 0.0f);
        auto const place = [&](float x) {
            engine::Vector3<float> const local = {x, step_y, 0.0f};
            engine::Vector3<float> placed;
            engine::transform_point_matrix4x3rm_dispatched(frame, local, placed);
            return placed;
        };
        auto const step_x = catwalk->step_x;
        auto const step_width = catwalk->step_width;
        if (left_enabled) {
            auto first = place(static_cast<float>(RAIL_OFFSET - (step_x + step_width)));
            auto const outer = place(static_cast<float>(-RAIL_OFFSET - step_x));
            first.y = rise + first.y;
            engine::Vector3<float> const second = {outer.x, rise + outer.y, outer.z};
            engine::Vector3<float> const middle = {(second.x + first.x) * 0.5f, (second.y + first.y) * 0.5f, (second.z + first.z) * 0.5f};
            advance_side(left_side, left_run.batch, index, remaining, first, second, middle);
        }
        if (right_enabled) {
            auto first = place(static_cast<float>(step_x + step_width + -RAIL_OFFSET));
            auto const outer = place(static_cast<float>(step_x + RAIL_OFFSET));
            first.y = rise + first.y;
            engine::Vector3<float> const second = {outer.x, rise + outer.y, outer.z};
            engine::Vector3<float> const middle = {(second.x + first.x) * 0.5f, (second.y + first.y) * 0.5f, (second.z + first.z) * 0.5f};
            advance_side(right_side, right_run.batch, index, remaining, first, second, middle);
        }
    }
    left_run.batch.flush();
    right_run.batch.flush();
}

}
