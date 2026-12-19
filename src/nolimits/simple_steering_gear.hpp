#pragma once

#include "engine/matrix.hpp"
#include "nolimits/averager.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/gear.hpp"

#include <array>
#include <cstdint>
#include <memory>

namespace nolimits {
struct Gear;
struct Car;

struct SimpleSteeringGear : Gear {
    SimpleSteeringGear(std::int32_t index, double new_half_bogie_spacing, engine::Vector3<double> const& new_coupler_offset, double track_width,
                         double new_wheel_pivot_height);
    void update_object_frames() override;
    void apply_pose() override;

    engine::Matrix4x3rm<float> render_frame;
    engine::Matrix4x3rm<float> axle_frame;
    engine::Matrix4x3rm<float> linked_frame;
    std::array<engine::Matrix4x3rm<float>, 2> wheel_frames;
    double half_wheel_spacing = 0;
    double wheel_pivot_height = 0;
    double axle_offset = 0;
    double linked_offset = 0;
    std::weak_ptr<Car> carrier_car;
    std::weak_ptr<Car> linked_car;
    bool follows_bank = false;
    bool has_linked_frame = false;

    void set_carrier_car(std::weak_ptr<Car> const& car, double new_axle_offset);
    void set_linked_car(std::weak_ptr<Car> const& car, double new_linked_offset);
};
}
