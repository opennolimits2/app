#include "nolimits/coupler_gear.hpp"

#include "engine/game_object.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/moving_object.hpp"
#include "engine/quaternion.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/spline.hpp"
#include "engine/vector.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/gear.hpp"
#include "nolimits/roll_thing_objects.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace nolimits {
void CouplerGear::apply_pose() {
    engine::convert(frame, render_frame);
    auto const first = coupled_cars[0].lock();
    if (first == nullptr) {
        return;
    }
    auto const second = coupled_cars[1].lock();
    if (second != nullptr) {
        auto const pivot_height = coupler_offset.y;
        auto const first_point = first->frame.transform_point({.x = 0, .y = pivot_height, .z = coupling_offsets[0]});
        auto const second_point = second->frame.transform_point({.x = 0, .y = pivot_height, .z = coupling_offsets[1]});
        auto inverse_rotation = frame;
        inverse_rotation.transpose_rotation();
        auto const local = inverse_rotation.rotate_vector(second_point - first_point);
        auto const pitch = std::atan2(local.y, -local.z);
        render_frame.translate_locally(0, static_cast<float>(pivot_height), 0);
        render_frame.rotate_locally_around_y(static_cast<float>(std::atan2(-local.x, -local.z)));
        render_frame.rotate_locally_around_x(static_cast<float>(pitch));
        render_frame.translate_locally(0, -static_cast<float>(pivot_height), 0);
        auto const center = engine::narrowed((first_point + second_point) * 0.5);
        render_frame.rows[0][3] = center.x;
        render_frame.rows[1][3] = center.y;
        render_frame.rows[2][3] = center.z;
        render_frame.translate_locally(0, -static_cast<float>(pivot_height), 0);
    }
}

CouplerGear::CouplerGear(std::int32_t index, double new_pivot_height)
    : Gear(index, 0.0, {.x = 0.0, .y = new_pivot_height, .z = 0.0}) {
    render_frame = engine::Matrix4x3rm<float>::identity();
    is_bogie = false;
}

void CouplerGear::update_object_frames() {
    NamedFrameBinding const binding{.name = nullptr, .frame = &render_frame};
    apply_named_frames(1, &binding);
}
}
