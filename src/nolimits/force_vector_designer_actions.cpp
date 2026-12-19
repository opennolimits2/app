#include "nolimits/force_vector_designer_dialog.hpp"

#include "engine/allege.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/spline.hpp"
#include "nolimits/force_vector_designer_setup_dialog.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/units.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {

namespace {

using Points = std::vector<engine::Spline::KeyValue>;

void clamp_graph_points(Points& points, std::int64_t start, double minimum, double maximum) {
    auto const count = static_cast<std::int64_t>(points.size());
    if (count - start <= 0) {
        return;
    }
    for (auto point = points.begin() + start; point != points.end(); ++point) {
        auto const scaled = units::g_force(point->value);
        if (scaled < minimum) {
            point->value = units::acceleration(minimum);
        } else if (scaled > maximum) {
            point->value = units::acceleration(maximum);
        }
    }
}

void clamp_roll_points(Points& points, std::int64_t start, double minimum, double maximum) {
    auto const count = static_cast<std::int64_t>(points.size());
    if (count - start <= 0) {
        return;
    }
    for (auto point = points.begin() + start; point != points.end(); ++point) {
        auto const degrees = point->value * degrees_per_radian;
        if (degrees < minimum) {
            point->value = minimum * radians_per_degree;
        } else if (degrees > maximum) {
            point->value = maximum * radians_per_degree;
        }
    }
}

void order_limits(double* minimum, double* maximum) {
    auto low = *minimum;
    auto high = *maximum;
    if (low == high) {
        low = low - 0.1;
        *minimum = low;
        high = high + 0.1;
        *maximum = high;
    } else if (low > high) {
        *minimum = high;
        *maximum = low;
    }
}

void truncate_points(Points& points) {
    if (points.size() > 2) {
        points.resize(2);
    }
}

}

double ForceSpline::evaluate(Points const& points, SplineInterpolationType type, double time) const {
    if (type == SplineInterpolationType::linear) {
        ASSERT(points.size() < std::size_t(INT32_MAX));
        return engine::Spline::interpolate_linear_pairs(static_cast<std::int32_t>(points.size()), points.empty() ? nullptr : points.data(), time);
    }
    if (type == SplineInterpolationType::hermite) {
        return evaluate_catmull_rom(points, time);
    }
    return engine::Spline::evaluate_interpolating_spline(interval_count, knots.data(), polynomials.data(), time);
}

void ForceVectorDesignerDialog::open_setup() {
    engine::IntrusivePointer<ForceVectorDesignerSetupDialog> const setup{new ForceVectorDesignerSetupDialog()};
    setup->settings = design.settings;
    if (setup->run_modal() == engine::gui::DialogResult::accepted) {
        design.settings = setup->settings;
        order_limits(&design.settings.minimum_vertical_g_force, &design.settings.maximum_vertical_g_force);
        order_limits(&design.settings.minimum_horizontal_g_force, &design.settings.maximum_horizontal_g_force);
        auto const start = static_cast<std::int64_t>(first_point_editable ^ 1);
        clamp_graph_points(design.vertical_points, start, design.settings.minimum_vertical_g_force, design.settings.maximum_vertical_g_force);
        clamp_graph_points(design.lateral_points, start, design.settings.minimum_horizontal_g_force, design.settings.maximum_horizontal_g_force);
        if (design.settings.absolute_roll) {
            clamp_roll_points(design.roll_points, start, design.settings.minimum_absolute_roll, design.settings.maximum_absolute_roll);
        } else {
            clamp_roll_points(design.roll_points, start, design.settings.minimum_relative_roll, design.settings.maximum_relative_roll);
        }
        rebuild_all_graphs();
    }
}

void ForceVectorDesignerDialog::clear_points() {
    truncate_points(design.vertical_points);
    truncate_points(design.lateral_points);
    truncate_points(design.roll_points);
    rebuild_all_graphs();
}

void ForceVectorDesignerDialog::update_focus_controls() {
    auto* const window = this;
    auto const saved_active = focus_fields_active;
    focus_fields_active = false;
    auto const first_index = -static_cast<std::int32_t>(static_cast<std::int8_t>(first_point_editable));
    window->set_view_enabled("focusdata.textfield", focus_point > first_index);
    window->set_view_enabled("focustime.textfield", focus_point > 1);
    double data = 0.0;
    auto const graph = focus_graph;
    Points const* points = nullptr;
    if (graph == ForceGraph::roll) {
        window->set_view_text("focusdatatype.label", "Focus Roll:");
        window->set_view_text("focusdataunit.label", design.settings.absolute_roll ? "0\302\260" : "0\302\260/s");
        points = &design.roll_points;
    } else if (graph == ForceGraph::lateral) {
        window->set_view_text("focusdataunit.label", "g");
        window->set_view_text("focusdatatype.label", "Focus Horz:");
        points = &design.lateral_points;
    } else if (graph == ForceGraph::vertical) {
        window->set_view_text("focusdataunit.label", "g");
        window->set_view_text("focusdatatype.label", "Focus Vert:");
        points = &design.vertical_points;
    } else {
        window->set_view_text("focusdataunit.label", "");
    }
    if (points != nullptr && focus_point != -1) {
        auto const& point = (*points)[focus_point];
        window->set_view_numeric("focustime.textfield", point.key);
        auto const& value_point = (*points)[focus_point];
        if (graph == ForceGraph::roll) {
            data = value_point.value * degrees_per_radian;
        } else {
            data = units::g_force(value_point.value);
        }
    } else {
        window->set_view_numeric("focustime.textfield", 0.0);
    }
    window->set_view_numeric("focusdata.textfield", data);
    focus_fields_active = saved_active;
}

void ForceVectorDesignerDialog::evaluate_design(bool refresh_start) {
    std::string message;
    double end_speed = 0.0;
    design.focus_limit_time = -1.0;
    if (refresh_start && focus_point != -1) {
        Points const* points = nullptr;
        if (focus_graph == ForceGraph::roll) {
            points = &design.roll_points;
        } else if (focus_graph == ForceGraph::lateral) {
            points = &design.lateral_points;
        } else if (focus_graph == ForceGraph::vertical) {
            points = &design.vertical_points;
        }
        if (points != nullptr) {
            design.focus_limit_time = (*points)[focus_point].key;
        }
    }
    auto const valid = design.integrate_design(refresh_start, &message, &end_speed, this);
    if (!refresh_start && valid) {
        design.start_speed = end_speed;
    }
    auto* const window = this;
    window->set_view_enabled("create.button", valid);
    window->set_view_numeric("endspeed.textfield", unit_system().get()->speed_to_unit(end_speed));
    window->set_view_text_string("message.label", &message);
    std::uint32_t color = valid ? 0xff000000 : 0xff0000ff;
    engine::gui::skin()->find_color(valid ? "textColor" : "darkRedTextColor", &color);
    window->set_view_color("message.label", color);
}

}
