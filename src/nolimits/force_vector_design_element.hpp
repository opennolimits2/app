#pragma once

#include "engine/scalar_math.hpp"
#include "engine/spline.hpp"
#include "nolimits/element.hpp"
#include "nolimits/element_frame.hpp"
#include "nolimits/force_spline.hpp"
#include "nolimits/settings.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
struct Editor;
struct ForceVectorDesignerDialog;

struct ForceVectorDesignElement : Element {
    ForceVectorDesignElement();
    ~ForceVectorDesignElement() override;

    double initial_vertical_acceleration;
    double initial_lateral_acceleration;
    double initial_absolute_roll;
    double initial_relative_roll;
    double focus_limit_time;
    std::vector<engine::Spline::KeyValue> speed_samples;
    double start_speed;
    double total_time;
    std::vector<engine::Spline::KeyValue> vertical_points;
    std::vector<engine::Spline::KeyValue> lateral_points;
    std::vector<engine::Spline::KeyValue> roll_points;
    FvdSettings settings;
    double reference_acceleration;
    std::array<ForceSpline, 3> splines;
    std::vector<ElementFrame> frames;
    ElementTrackData track_data;

    void begin_edit(Editor* editor) override;
    void end_edit(Editor* editor) override;
    void set_initial_accelerations(double vertical, double lateral, double roll);
    bool read_initial_accelerations(double* first, double* second, double* vertical, double* lateral, double* roll);
    bool integrate_design(bool refresh_start, std::string* message, double* end_speed, ForceVectorDesignerDialog* dialog);
    void reset_samples();

private:
    static void reset_curve(std::vector<engine::Spline::KeyValue>& points, double const& total_time, double value);
};

constexpr auto degrees_per_radian = 0x1.ca5dc1a63c1f8p5;
constexpr auto radians_per_degree = engine::radians(1.0);

}
