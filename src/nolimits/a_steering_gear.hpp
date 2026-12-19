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
struct ASteeringGear;
struct Car;

struct ASteeringGear : Gear {
    ASteeringGear(std::int32_t index, bool new_has_steering_linkage, bool new_swings_before_steering, double new_half_bogie_spacing,
                    engine::Vector3<double> const& new_coupler_offset, double track_width, double new_kingpin_offset,
                    double new_wheel_pivot_height, double new_steering_arm_x, double new_steering_arm_z);
    void update_object_frames() override;
    void apply_pose() override;
    ASteeringGear* steering_gear() const override;

    engine::Matrix4x3rm<float> render_frame;
    engine::Matrix4x3rm<float> axle_frame;
    std::array<engine::Matrix4x3rm<float>, 2> knuckle_frames;
    std::array<engine::Matrix4x3rm<float>, 2> swing_frames;
    engine::Matrix4x3rm<float> tie_rod_frame;
    std::array<double, 4> steering_angles = {};
    double half_wheel_spacing = 0;
    double axle_offset = 0;
    double kingpin_offset = 0;
    double wheel_pivot_height = 0;
    double steering_arm_x = 0;
    double steering_arm_z = 0;
    double maximum_steering_angle = 0;
    std::weak_ptr<Car> carrier_car;
    bool has_steering_linkage = false;
    bool swings_before_steering = false;
    bool follows_bank = false;

    void set_carrier_car(std::weak_ptr<Car> const& car, double new_axle_offset);

private:
    static void place_knuckle_frame(engine::Matrix4x3rm<float>& knuckle_frame, engine::Matrix4x3rm<float> const& source, float offset, float angle);
    static bool solve_steering_linkage(double& angle, double track_width, double arm_angle, double arm_length, double steering_angle);
};
}
