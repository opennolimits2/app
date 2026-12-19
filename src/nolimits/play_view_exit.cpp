#include "nolimits/external_ride_camera.hpp"

#include "engine/allege.hpp"
#include "engine/linear_algebra.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/external_ride_view.hpp"
#include "nolimits/play_view.hpp"
#include "nolimits/ride.hpp"
#include "nolimits/ride_view.hpp"
#include "nolimits/train.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {
namespace {

engine::Vector3<float> exit_forward(float x, float z) {
    auto const length = std::sqrt(z * z + (x * x + 0.0f));
    if (!(length > 0x1p-22f)) {
        return {.x = 0, .y = 0, .z = -1.0f};
    }
    auto const inverse = 1.0f / length;
    return {.x = x * inverse, .y = 0.0f * inverse, .z = z * inverse};
}
}

bool RideView::exit_placement(ViewExitPlacement* placement) const {
    if (!listener_valid) {
        placement->harness_open = false;
        return false;
    }
    auto const* const ride = static_cast<Ride const*>(ride_object);
    if (ride == nullptr) {
        placement->harness_open = false;
        return false;
    }
    placement->position = {.x = 0, .y = 0, .z = -1.0f};
    placement->up = {.x = 0, .y = 1.0f, .z = 0};
    auto const* const train = ride->train();
    auto harness_open = false;
    auto in_eye_frame = true;
    auto x = 0.0f;
    auto z = -1.0f;
    if (train != nullptr) {
        harness_open = train->harness_position == 1.0f;
        auto const* const owner = train->owner_coaster;
        if (owner != nullptr) {
            auto const station_switch = owner->station_switch_of_train(train);
            auto const* const style = owner->style.get();
            if (style != nullptr) {
                if (style->train_shape.relative_ride_exit) {
                    placement->position = style->train_shape.ride_exit_offset;
                } else if (ride->car_index >= 0 && ride->car_index < static_cast<std::int32_t>(train->cars.size())) {
                    auto const reversed = train->reversed;
                    auto const car_index = static_cast<std::int64_t>(ride->car_index);
                    ASSERT_VECTOR_INDEX(static_cast<std::uint64_t>(car_index), train->cars.size());
                    auto const* const car = train->cars[static_cast<std::size_t>(car_index)].get();
                    engine::Matrix4x3rm<float> car_frame;
                    engine::convert(car->frame, car_frame);
                    engine::Matrix4x3rm<float> inverse;
                    car_frame.invert_similarity_into(inverse);
                    engine::Vector3<float> const eye = {.x = eye_matrix.rows[0][3], .y = eye_matrix.rows[1][3], .z = eye_matrix.rows[2][3]};
                    engine::Vector3<float> local;
                    engine::transform_point_matrix4x3rm_dispatched(inverse, eye, local);
                    auto const flipped = station_switch != reversed;
                    auto const& ride_exit_offset = style->train_shape.ride_exit_offset;
                    auto const offset_depth = ride_exit_offset.z;
                    engine::Vector3<float> const exit_point = {.x = flipped ? offset_depth : -offset_depth,
                                                             .y = local.y + ride_exit_offset.y,
                                                             .z = local.z + ride_exit_offset.x};
                    engine::Vector3<float> const side = {.x = flipped ? -1.0f : 1.0f, .y = 0, .z = 0};
                    engine::Vector3<float> world;
                    engine::transform_point_matrix4x3rm_dispatched(car_frame, exit_point, world);
                    placement->position = world;
                    auto const rotated = car_frame.rotate_vector(side);
                    x = rotated.x;
                    z = rotated.z;
                    in_eye_frame = false;
                }
            }
        }
    }
    placement->forward = exit_forward(x, z);
    if (in_eye_frame) {
        engine::Vector3<float> world;
        engine::transform_point_matrix4x3rm_dispatched(eye_matrix, placement->position, world);
        placement->position = world;
        placement->forward = eye_matrix.rotate_vector(placement->forward);
    }
    placement->position_valid = true;
    placement->orientation_valid = true;
    placement->harness_open = harness_open;
    return true;
}

bool NLExternalRideView::exit_placement(ViewExitPlacement* placement) const {
    if (camera_object == nullptr) {
        return false;
    }
    placement->harness_open = camera_object->morphing_enabled;
    if (!camera_object->view_active) {
        return false;
    }
    if (!camera_object->exit_view_enabled) {
        return false;
    }
    placement->position = {.x = camera_object->exit_view_position.x,
                           .y = camera_object->exit_view_position.y,
                           .z = camera_object->exit_view_position.z};
    placement->up = {.x = 0, .y = 1.0f, .z = 0};
    auto const* const camera = camera_object.get();
    placement->forward = exit_forward(camera->exit_view_look_direction.x, camera->exit_view_look_direction.z);
    if (!camera_object->exit_view_absolute) {
        auto const& frame = camera_object->matrix;
        engine::Vector3<float> world;
        engine::transform_point_matrix4x3rm_dispatched(frame, placement->position, world);
        placement->position = world;
        placement->up = frame.rotate_vector(placement->up);
        placement->forward = frame.rotate_vector(placement->forward);
    }
    placement->position_valid = true;
    placement->orientation_valid = true;
    return true;
}
}
