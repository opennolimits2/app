#pragma once

#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/averager.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/track_position.hpp"
#include "nolimits/track_range.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
struct RollThing;
struct Gear;
struct ASteeringGear;

struct Gear : RollThing {
    Gear(std::int32_t index, double new_half_bogie_spacing, engine::Vector3<double> const& new_coupler_offset);
    ~Gear() override;
    void set_on_track(bool all_bogies_on_track) override;
    Gear* balancing_gear() const override;
    engine::Matrix4x3rm<double> const* current_frame() const override;
    virtual ASteeringGear* steering_gear() const;

    std::array<engine::Matrix4x3rm<double>, 2> bogie_frames;
    engine::Matrix4x3rm<double> frame;
    double train_offset = 0;
    double train_point_offset = 0;
    double four_dimensional_parameter = 0;
    std::array<double, 2> bogie_four_dimensional_parameters = {};
    std::array<NLTrackPos, 2> bogie_positions;
    std::array<NLTrackPos, 2> previous_bogie_positions;
    std::array<TrackRanges, 2> bogie_ranges;
    engine::Vector3<double> coupling_point;
    engine::Vector3<double> pivot_point;
    engine::Vector3<double> coupler_offset = {};
    double half_bogie_spacing = 0;
    std::int32_t lock_car_index = -1;
    bool four_dimensional_parameter_valid = false;
    bool coupled_at_pivot = false;
    bool has_rear_bogie = false;
    bool is_bogie = false;

    void set_bogie_frames(std::array<engine::Matrix4x3rm<double>, 2> const& frames);
    void set_bogie_four_dimensional_parameters(std::array<double, 2> const& parameters);
    void apply_render_frame();
    engine::Vector3<float> bogie_position() const;

protected:
    static void place_wheel_frame(engine::Matrix4x3rm<float>& wheel_frame, engine::Matrix4x3rm<float> const& axle_frame, double wheel_pivot_height, float angle);
};
}
