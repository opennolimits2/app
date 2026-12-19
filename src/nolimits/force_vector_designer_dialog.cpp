#include "nolimits/force_vector_designer_dialog.hpp"

#include "engine/allege.hpp"
#include "engine/color.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/canvas_view.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_pop_up_menu.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/pop_up_menu.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/scalar_math.hpp"
#include "engine/spline.hpp"
#include "engine/text_format.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/config.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/editor_import_coaster.hpp"
#include "nolimits/force_vector_designer_setup_dialog.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/help_browser.hpp"
#include "engine/numeric_locale_scope.hpp"
#include "nolimits/park.hpp"
#include "nolimits/unit_system_calls.hpp"
#include "nolimits/units.hpp"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
constexpr auto NEGATIVE_ROUNDING_BIAS = -0.49999988f;
constexpr auto POSITIVE_ROUNDING_BIAS = 0.5f;

std::int32_t rounded_pixels(float value) {
    auto const bias = value >= 0.0f ? POSITIVE_ROUNDING_BIAS : NEGATIVE_ROUNDING_BIAS;
    return static_cast<std::int32_t>(value + bias);
}
}

ForceVectorDesignerDialog::ForceVectorDesignerDialog() {
    for (auto& recent : recent_designs) {
        recent.settings.reset();
    }
    recent_count = 0;
    first_point_editable = true;
    closed = 0;
    focus_fields_active = true;
    focus_time = 0.0;
    focus_value = 0.0;
    auto const gui_scale = engine::gui::scale();
    auto const scaled_size = gui_scale * 6.0f;
    auto const first_bias = scaled_size < 0.0f ? NEGATIVE_ROUNDING_BIAS : POSITIVE_ROUNDING_BIAS;
    auto const size = static_cast<std::int32_t>(scaled_size + first_bias);
    pick_distance_squared = size * size;
    drag_margin = rounded_pixels(2.0f * gui_scale);
    selected_marker_size = rounded_pixels(3.0f * gui_scale);
    marker_size = rounded_pixels(2.0f * gui_scale);
    graph_top = rounded_pixels(22.0f * gui_scale);
    graph_left = rounded_pixels(10.0f * gui_scale);
    graph_bottom = rounded_pixels(12.0f * gui_scale);
    graph_right = rounded_pixels(5.0f * gui_scale);
    dragged_vertical_point = -1;
    dragged_lateral_point = -1;
    dragged_roll_point = -1;
    zoom_x = 1;
    zoom_y = 1;
    focus_point = -1;
    focus_graph = ForceGraph::none;
    {
        engine::FilePath const layout_path("base:data/gui/editor/experimental/forcevectordesignerwindow.xml");
        load_path(layout_path, false);
    }
    auto& window = *this;
    auto total_time = window.find_text_field_view("totaltime.textfield");
    if (total_time.get() != nullptr) {
        total_time->set_number_range(1.0, 100.0);
    }
    auto sampling = window.find_text_field_view("samplingfreq.textfield");
    total_time.reset();
    if (sampling.get() != nullptr) {
        sampling->set_number_range(20.0, 1000.0);
    }
    {
        auto combo = window.find_combo_box_view("roll.combobox");
        if (combo.get() != nullptr) {
            combo->clear_items(false);
            combo->add_item("Relative Roll", false);
            combo->add_item("Absolute Roll", true);
        }
    }
}

void ForceVectorDesignerDialog::help_requested() {
    HelpBrowser::open_page("pages/forcevector.html");
}

ForceVectorDesignerDialog::~ForceVectorDesignerDialog() = default;

void ForceVectorDesignerDialog::update_controls() {
    closed = 0;
    double lateral = 0.0;
    double roll = 0.0;
    double vertical = 0.0;
    set_view_enabled("recent.button", recent_count > 0);
    design.begin_edit(editor_instance.get());
    auto const found = design.read_initial_accelerations(nullptr, nullptr, &vertical, &lateral, &roll);
    first_point_editable = !found;
    if (found) {
        design.initial_vertical_acceleration = vertical;
        if (design.vertical_points.front().value != vertical) {
            design.vertical_points.front().value = vertical;
            rebuild_spline(0);
        }
        design.initial_lateral_acceleration = lateral;
        if (design.lateral_points.front().value != lateral) {
            design.lateral_points.front().value = lateral;
            rebuild_spline(1);
        }
        design.initial_absolute_roll = roll;
    } else {
        design.initial_vertical_acceleration = config::gravity;
        if (design.vertical_points.front().value != config::gravity) {
            design.vertical_points.front().value = config::gravity;
            rebuild_spline(0);
        }
        design.initial_lateral_acceleration = 0.0;
        if (design.lateral_points.front().value != 0.0) {
            design.lateral_points.front().value = 0.0;
            rebuild_spline(1);
        }
        design.initial_absolute_roll = 0.0;
    }
    auto const initial_roll = design.settings.absolute_roll ? design.initial_absolute_roll : design.initial_relative_roll;
    if (design.roll_points.front().value != initial_roll) {
        design.roll_points.front().value = initial_roll;
        rebuild_spline(2);
    }
    Dialog::update_controls();
    rebuild_all_graphs();
}

void ForceVectorDesignerDialog::rebuild_spline(std::size_t graph) {
    auto* const points = graph == 0 ? &design.vertical_points : graph == 1 ? &design.lateral_points : &design.roll_points;
    design.splines[graph].rebuild(*points);
}

void ForceVectorDesignerDialog::rebuild_all_graphs() {
    rebuild_spline(0);
    draw_vertical_graph();
    rebuild_spline(1);
    draw_lateral_graph();
    rebuild_spline(2);
    draw_roll_graph();
    update_focus_controls();
    evaluate_design(true);
}

bool ForceVectorDesignerDialog::confirm_close(engine::gui::DialogResult reason) {
    closed = 1;
    auto const confirmed = Dialog::confirm_close(reason);
    if (confirmed) {
        auto* const editor = editor_instance.get();
        design.initial_vertical_acceleration = design.vertical_points.front().value;
        design.initial_lateral_acceleration = design.lateral_points.front().value;
        auto const roll = design.roll_points.front().value;
        if (design.settings.absolute_roll) {
            design.initial_absolute_roll = roll;
        } else {
            design.initial_relative_roll = roll;
        }
        if (design.editing == 0) {
            engine::Tools::intern_error("element not init'd");
        }
        design.undo_held_command(editor);
        if (editor != nullptr) {
            if (editor->park != nullptr) {
                editor->park->recording = design.previous_recording;
            }
            editor->set_tool_mode(design.previous_tool_mode);
        }
        design.editing = 0;
    }
    set_centered(false);
    return confirmed;
}

void ForceVectorDesignerDialog::settings_remembered() {
}

void ForceVectorDesignerDialog::settings_restored() {
}

void ForceVectorDesignerDialog::exchange_data(engine::gui::DataExchange* exchange) {
    using namespace engine::gui;
    if (exchange->direction == DataExchangeDirection::from_controls) {
        if (exchange->targets_view("startspeed.textfield")) {
            double speed = 0.0;
            exchange->double_value("startspeed.textfield", &speed);
            design.start_speed = unit_system().get()->speed_from_unit(speed);
        }
    } else if (exchange->direction == DataExchangeDirection::to_controls) {
        double speed = unit_system().get()->speed_to_unit(design.start_speed);
        exchange->double_value("startspeed.textfield", &speed);
    }
    exchange->set_label_text("startspeedunit.label", unit_system().get()->speed_unit_name());
    exchange->set_label_text("endspeedunit.label", unit_system().get()->speed_unit_name());
    exchange->double_value("totaltime.textfield", &design.total_time);
    exchange->validate_number_range_effect("totaltime.textfield", 1.0, 1000.0);
    exchange->double_value("focustime.textfield", &focus_time);
    exchange->double_value("focusdata.textfield", &focus_value);
    exchange->float_value("transparency.slider", &design.settings.transparency);
    if (exchange->direction == DataExchangeDirection::to_controls) {
        std::int32_t selection = design.settings.absolute_roll;
        exchange->integer("roll.combobox", &selection);
    } else if (exchange->direction == DataExchangeDirection::from_controls) {
        if (exchange->targets_view("roll.combobox")) {
            std::int32_t selection = 0;
            exchange->integer("roll.combobox", &selection);
            design.settings.absolute_roll = selection != 0;
        }
    }
}

void ForceVectorDesignerDialog::accept_design() {
    for (std::int64_t index = recent_count; index >= 1; --index) {
        if (static_cast<std::uint64_t>(index) > 9) {
            continue;
        }
        auto& source = recent_designs[static_cast<std::size_t>(index - 1)];
        auto& target = recent_designs[static_cast<std::size_t>(index)];
        target.start_speed = source.start_speed;
        target.total_time = source.total_time;
        target.vertical_points = source.vertical_points;
        target.lateral_points = source.lateral_points;
        target.roll_points = source.roll_points;
        target.settings = source.settings;
    }
    auto& newest = recent_designs[0];
    newest.start_speed = design.start_speed;
    newest.total_time = design.total_time;
    newest.vertical_points = design.vertical_points;
    newest.lateral_points = design.lateral_points;
    newest.roll_points = design.roll_points;
    newest.settings = design.settings;
    if (recent_count < 10) {
        recent_count = recent_count + 1;
    }
    set_view_enabled("recent.button", recent_count > 0);
    evaluate_design(false);
    fire_activated_event(1);
}

void ForceVectorDesignerDialog::choose_recent_design() {
    if (recent_count < 1) {
        return;
    }
    auto menu = engine::gui::create_menu_item_menu();
    std::string text;
    for (std::int32_t index = 0; index < recent_count; ++index) {
        auto const speed = unit_system().get()->speed_to_unit(recent_designs[static_cast<std::size_t>(index)].start_speed);
        auto const* const unit = unit_system().get()->speed_unit_name();
        engine::format_text(text, "Start speed %g%s Total Length: %g sec", speed, unit, recent_designs[static_cast<std::size_t>(index)].total_time);
        menu->add_text_item(text.c_str());
    }
    engine::gui::PopUpMenu pop_up(menu.get(), nullptr, {.focused = true});
    auto const selected = pop_up.show(0, nullptr);
    if (selected != -1) {
        auto const transparency = design.settings.transparency;
        auto& source = recent_designs[static_cast<std::size_t>(selected)];
        design.start_speed = source.start_speed;
        design.total_time = source.total_time;
        if (&design.start_speed != &source.start_speed) {
            design.vertical_points = source.vertical_points;
            design.lateral_points = source.lateral_points;
            design.roll_points = source.roll_points;
        }
        design.settings = source.settings;
        design.settings.transparency = transparency;
        auto* const window = this;
        window->set_view_boolean("constantspeed.checkbox", design.settings.constant_speed);
        window->set_view_integer("roll.combobox", design.settings.absolute_roll);
        window->set_view_numeric("totaltime.textfield", design.total_time);
        window->set_view_numeric("startspeed.textfield", unit_system().get()->speed_to_unit(design.start_speed));
        rebuild_all_graphs();
    }
}

void ForceVectorDesignerDialog::set_focus(std::int32_t point, std::int32_t graph) {
    auto const redraw = [this](ForceGraph drawn) {
        if (drawn == ForceGraph::roll) {
            draw_roll_graph();
        } else if (drawn == ForceGraph::lateral) {
            draw_lateral_graph();
        } else if (drawn == ForceGraph::vertical) {
            draw_vertical_graph();
        }
    };
    if (focus_point == point) {
        if (static_cast<std::int32_t>(focus_graph) == graph) {
            return;
        }
    } else {
        focus_point = point;
    }
    if (static_cast<std::int32_t>(focus_graph) != graph) {
        auto const previous = focus_graph;
        focus_graph = static_cast<ForceGraph>(graph);
        redraw(previous);
        graph = static_cast<std::int32_t>(focus_graph);
    }
    redraw(static_cast<ForceGraph>(graph));
    update_focus_controls();
}

engine::Spline::KeyValue ForceVectorDesignerDialog::vertical_point_from_pixel(engine::gui::Rect const* area, std::int32_t x, std::int32_t y) const {
    double time = 0.0;
    double value = 0.0;
    if (area->width != 0) {
        time = design.total_time * (static_cast<double>(x - area->x) / static_cast<double>(area->width));
    }
    if (area->height != 0) {
        auto const fraction = static_cast<double>(y - area->y) / static_cast<double>(area->height);
        auto const maximum = design.settings.maximum_vertical_g_force;
        value = units::acceleration(fraction * (design.settings.minimum_vertical_g_force - maximum) + maximum);
    }
    return {.key = time, .value = value};
}

engine::Spline::KeyValue ForceVectorDesignerDialog::lateral_point_from_pixel(engine::gui::Rect const* area, std::int32_t x, std::int32_t y) const {
    double time = 0.0;
    double value = 0.0;
    if (area->width != 0) {
        time = design.total_time * static_cast<double>(static_cast<float>(x - area->x) / static_cast<float>(area->width));
    }
    if (area->height != 0) {
        auto const fraction = static_cast<double>(y - area->y) / static_cast<double>(area->height);
        auto const maximum = design.settings.maximum_horizontal_g_force;
        value = units::acceleration(fraction * (design.settings.minimum_horizontal_g_force - maximum) + maximum);
    }
    return {.key = time, .value = value};
}

engine::Spline::KeyValue ForceVectorDesignerDialog::roll_point_from_pixel(engine::gui::Rect const* area, std::int32_t x, std::int32_t y) const {
    double time = 0.0;
    double value = 0.0;
    if (area->width != 0) {
        time = design.total_time * static_cast<double>(static_cast<float>(x - area->x) / static_cast<float>(area->width));
    }
    if (area->height != 0) {
        auto const absolute = design.settings.absolute_roll;
        auto const maximum = absolute ? design.settings.maximum_absolute_roll : design.settings.maximum_relative_roll;
        auto const minimum = absolute ? design.settings.minimum_absolute_roll : design.settings.minimum_relative_roll;
        auto const fraction = static_cast<double>(y - area->y) / static_cast<double>(area->height);
        value = (fraction * (minimum - maximum) + maximum) * radians_per_degree;
    }
    return {.key = time, .value = value};
}

void ForceVectorDesignerDialog::show_time_information(double time) {
    std::string message;
    auto const roll = design.splines[2].evaluate(design.roll_points, design.settings.roll_spline_type, time);
    auto const vertical = design.splines[0].evaluate(design.vertical_points, design.settings.vertical_spline_type, time);
    auto const lateral = design.splines[1].evaluate(design.lateral_points, design.settings.horizontal_spline_type, time);
    double speed = 0.0;
    if (!design.speed_samples.empty()) {
        float best_distance = FLT_MAX;
        float best_speed = 0.0f;
        for (auto const& sample : design.speed_samples) {
            auto const distance = std::fabs(static_cast<float>(sample.key - time));
            auto const sample_speed = static_cast<float>(sample.value);
            auto const closer = distance < best_distance;
            best_speed = closer ? sample_speed : best_speed;
            best_distance = closer ? distance : best_distance;
        }
        speed = static_cast<double>(best_speed);
    }
    engine::NumericLocaleScope scope;
    auto* const window = this;
    engine::format_text(message, "Time: %.2f sec", time);
    window->set_view_text_string("timeinfo.label", &message);
    engine::format_text(message, "Vert: %.2f g", units::g_force(vertical));
    window->set_view_text_string("vertinfo.label", &message);
    engine::format_text(message, "Horz: %.2f g", units::g_force(lateral));
    window->set_view_text_string("horzinfo.label", &message);
    engine::format_text(message, "Roll: %.2f %s", roll * degrees_per_radian,
                      design.settings.absolute_roll ? "\302\260" : "\302\260/sec");
    window->set_view_text_string("rollinfo.label", &message);
    auto const displayed_speed = unit_system().get()->speed_to_unit(speed);
    engine::format_text(message, "Spd: %.2f %s", displayed_speed, unit_system().get()->speed_unit_name());
    window->set_view_text_string("speedinfo.label", &message);
}

namespace {
constexpr auto NEGATIVE_ROUNDING_BIAS_DOUBLE = -0x1.ffffffffffffcp-2;

std::uint8_t transparency_alpha(float transparency) {
    if (!(transparency > 0.0f)) {
        return 0xff;
    }
    if (transparency >= 1.0f) {
        return 0;
    }
    auto const scaled = transparency * 255.0f;
    auto const rounded = static_cast<std::int32_t>(scaled + (scaled < 0.0f ? -0.49999988f : 0.5f));
    return static_cast<std::uint8_t>(rounded ^ 0xff);
}

std::int32_t rounded(double value) {
    return static_cast<std::int32_t>(value + (value < 0.0 ? NEGATIVE_ROUNDING_BIAS_DOUBLE : 0.5));
}
}

double ForceVectorDesignerDialog::pixel_offset(Band band, double value, double height) const {
    auto const& settings = design.settings;
    if (band == Band::vertical) {
        auto const maximum = settings.maximum_vertical_g_force;
        return ((units::g_force(value) - maximum) / (settings.minimum_vertical_g_force - maximum)) * height;
    }
    if (band == Band::lateral) {
        auto const maximum = settings.maximum_horizontal_g_force;
        return ((units::g_force(value) - maximum) / (settings.minimum_horizontal_g_force - maximum)) * height;
    }
    auto const absolute = settings.absolute_roll;
    auto const maximum = absolute ? settings.maximum_absolute_roll : settings.maximum_relative_roll;
    auto const minimum = absolute ? settings.minimum_absolute_roll : settings.minimum_relative_roll;
    return (((value * degrees_per_radian) - maximum) / (minimum - maximum)) * height;
}

void ForceVectorDesignerDialog::draw_force_band(std::int32_t band_index) {
    auto const band = static_cast<Band>(band_index);
    auto& design = this->design;
    auto canvas = find_canvas_view("graph.canvas");
    if (canvas.get() == nullptr) {
        return;
    }
    auto graphics = canvas->create_graphics();
    if (graphics == nullptr) {
        return;
    }
    auto const canvas_height = canvas->rect.height;
    auto const third = canvas_height / 3;
    auto const canvas_width = canvas->rect.width;
    std::int32_t band_top = 0;
    std::int32_t band_height = third;
    if (band == Band::lateral) {
        band_top = third;
    } else if (band == Band::roll) {
        band_top = third * 2;
        band_height = canvas_height - band_top;
    }
    engine::gui::Rect const background = {.x = 0, .y = band_top, .width = canvas_width, .height = band_height};
    auto const left = graph_left;
    auto const top = graph_top;
    auto const raw_width = canvas_width - (left + graph_right);
    auto const area_width = raw_width > 0 ? raw_width : 0;
    auto const raw_height = band_height - (top + graph_bottom);
    auto const area_height = raw_height > 0 ? raw_height : 0;
    auto const origin_y = top + band_top;
    engine::gui::Rect const area = {.x = left, .y = origin_y, .width = area_width, .height = area_height};
    if (band == Band::roll) {
        draw_roll_grid(graphics.get(), &background, &area);
    } else {
        draw_force_grid(band == Band::lateral ? 1 : 0, graphics.get(), &background, &area);
    }
    auto const alpha = transparency_alpha(design.settings.transparency);
    auto const base = band == Band::vertical ? 0x000000ff : band == Band::lateral ? 0x0000ff00 : 0x00ff7f00;
    engine::PackedColor color = {.channels = (base & 0x00ffffffu) | (static_cast<std::uint32_t>(alpha) << 24)};
    graphics->set_color(color.channels);
    char const* title = "Vertical G-Force";
    if (band == Band::lateral) {
        title = "Lateral G-Force";
    } else if (band == Band::roll) {
        title = design.settings.absolute_roll ? "Absolute Roll" : "Relative Roll";
    }
    graphics->print_c_text(background.x, background.y, engine::gui::LabelAlignment::start, engine::gui::LabelAlignment::start, title);
    color.set_alpha(0xff);
    graphics->set_color(color.channels);
    auto const& points = band == Band::vertical ? design.vertical_points : band == Band::lateral ? design.lateral_points : design.roll_points;
    auto const& spline = design.splines[static_cast<std::size_t>(band_index)];
    auto const spline_type = band == Band::vertical ? design.settings.vertical_spline_type
                             : band == Band::lateral ? design.settings.horizontal_spline_type
                                                     : design.settings.roll_spline_type;
    auto const columns = canvas_width;
    auto const area_width_double = static_cast<double>(area_width);
    auto const area_height_double = static_cast<double>(area_height);
    auto const time_at_column = [&](std::int32_t column) {
        if (band == Band::vertical) {
            return (static_cast<double>(column) / area_width_double) * design.total_time;
        }
        return design.total_time * static_cast<double>(static_cast<float>(column) / static_cast<float>(area_width));
    };
    if (columns >= 1) {
        auto time = raw_width >= 1 ? time_at_column(-left) : 0.0;
        auto value = spline.evaluate(points, spline_type, time);
        auto remaining = columns - 1;
        if (remaining != 0) {
            auto previous_y = origin_y + rounded(pixel_offset(band, value, area_height_double));
            auto previous_x = left + rounded((time / design.total_time) * area_width_double);
            auto column = 1 - left;
            for (; remaining != 0; --remaining) {
                time = raw_width >= 1 ? time_at_column(column) : 0.0;
                value = spline.evaluate(points, spline_type, time);
                auto const x = left + rounded((time / design.total_time) * area_width_double);
                auto const y = origin_y + rounded(pixel_offset(band, value, area_height_double));
                graphics->draw_line(previous_x, previous_y, x, y);
                ++column;
                previous_y = y;
                previous_x = x;
            }
        }
    }
    auto const count = points.size();
    for (std::size_t index = 0; index < count; ++index) {
        auto const& point = points[index];
        auto const x_offset = (point.key / design.total_time) * area_width_double;
        auto const y_offset = pixel_offset(band, point.value, area_height_double);
        auto const is_focus = static_cast<std::uint64_t>(index) == static_cast<std::uint32_t>(focus_point);
        auto const selected = is_focus && static_cast<std::int32_t>(focus_graph) == band_index + 1;
        auto const size = selected ? selected_marker_size : marker_size;
        auto const saved_color = graphics->current_color();
        graphics->set_color(selected ? 0xffffa032 : 0xffffffff);
        auto const x = left + static_cast<std::int32_t>(x_offset + (x_offset < 0.0 ? NEGATIVE_ROUNDING_BIAS_DOUBLE : 0.5));
        auto const y = origin_y + static_cast<std::int32_t>(y_offset + (y_offset < 0.0 ? NEGATIVE_ROUNDING_BIAS_DOUBLE : 0.5));
        graphics->draw_line(x - size, y, x, y + size);
        graphics->draw_line(x, y + size, x + size, y);
        graphics->draw_line(x + size, y, x, y - size);
        graphics->draw_line(x, y - size, x - size, y);
        graphics->set_color(saved_color);
    }
    canvas->present_graphics(graphics, &background);
}

void ForceVectorDesignerDialog::draw_vertical_graph() {
    draw_force_band(0);
}

void ForceVectorDesignerDialog::draw_lateral_graph() {
    draw_force_band(1);
}

void ForceVectorDesignerDialog::draw_roll_graph() {
    draw_force_band(2);
}

namespace {
using engine::Spline::KeyValue;

using engine::gui::Rect;

using Points = std::vector<KeyValue>;

constexpr std::int32_t MAXIMUM_ZOOM = 9;

constexpr auto MINIMUM_FOCUS_TIME = 0.01f;
}

struct Bands {
    std::int32_t canvas_width;
    std::int32_t canvas_height;
    std::int32_t third;
    std::int32_t double_third;
    std::int32_t width;
    std::int32_t raw_width;
    std::int32_t height;
    std::int32_t roll_height;
    Rect vertical;
    Rect lateral;
    Rect roll;
};

struct Nearest {
    std::int32_t index = -1;
    std::int32_t distance = 0;
    bool near_in_time = false;
};

void ForceVectorDesignerDialog::erase_point(Points& points, std::int32_t index) {
    points.erase(points.begin() + index);
}

bool ForceVectorDesignerDialog::trim_points(Points& points, double total_time) {
    if (points.size() < 3) {
        return false;
    }
    bool changed = false;
    for (auto index = static_cast<std::int64_t>(points.size()) - 1; index >= 2; --index) {
        if (points[index].key >= total_time) {
            erase_point(points, static_cast<std::int32_t>(index));
            changed = true;
        }
    }
    return changed;
}

bool ForceVectorDesignerDialog::inside_band(std::int32_t x, std::int32_t y, std::int32_t canvas_width, std::int32_t band_top, std::int32_t band_bottom) {
    return band_top <= y && canvas_width > x && band_bottom > y;
}

Bands ForceVectorDesignerDialog::measure_bands(engine::gui::CanvasView const* canvas) const {
    Bands bands{};
    bands.canvas_width = canvas->rect.width;
    bands.canvas_height = canvas->rect.height;
    bands.third = bands.canvas_height / 3;
    bands.double_third = bands.third * 2;
    auto const left = graph_left;
    auto const top = graph_top;
    bands.raw_width = bands.canvas_width - (left + graph_right);
    bands.width = bands.raw_width > 0 ? bands.raw_width : 0;
    auto const raw_height = bands.third - (top + graph_bottom);
    bands.height = raw_height > 0 ? raw_height : 0;
    auto const raw_roll_height = bands.canvas_height - (top + graph_bottom) - bands.double_third;
    bands.roll_height = raw_roll_height > 0 ? raw_roll_height : 0;
    bands.vertical = {.x = left, .y = top, .width = bands.width, .height = bands.height};
    bands.lateral = {.x = left, .y = top + bands.third, .width = bands.width, .height = bands.height};
    bands.roll = {.x = left, .y = top + bands.double_third, .width = bands.width, .height = bands.roll_height};
    return bands;
}

Nearest ForceVectorDesignerDialog::nearest_point(Band band, Points const& points, Rect const& area, std::int64_t first_index, std::int32_t x, std::int32_t y,
                                                   bool track_time) const {
    Nearest nearest;
    auto const total_time = design.total_time;
    auto const width = static_cast<double>(area.width);
    auto const height = static_cast<double>(area.height);
    auto const offset_x = graph_left - x;
    auto const offset_y = area.y - y;
    auto const count = static_cast<std::int64_t>(points.size());
    for (auto index = first_index; index < count; ++index) {
        auto const& point = points[index];
        auto const pixel_x = engine::round_to_integer((point.key / total_time) * width);
        auto const pixel_y = engine::round_to_integer(pixel_offset(band, point.value, height));
        auto const horizontal = (offset_x + pixel_x) * (offset_x + pixel_x);
        auto const distance = (offset_y + pixel_y) * (offset_y + pixel_y) + horizontal;
        if (distance <= pick_distance_squared) {
            if (nearest.index == -1 || distance < nearest.distance) {
                nearest.distance = distance;
                nearest.index = static_cast<std::int32_t>(index);
            }
        }
        if (track_time) {
            nearest.near_in_time = (horizontal < pick_distance_squared) || nearest.near_in_time;
        }
    }
    return nearest;
}

bool ForceVectorDesignerDialog::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (data->type > static_cast<std::uint8_t>(engine::gui::ViewEvent::canvas_resized)) {
        return false;
    }
    auto* const window = this;
    auto const apply_zoom = [this, window]() {
        auto canvas = window->find_canvas_view("graph.canvas");
        if (canvas.get() == nullptr) {
            return;
        }
        Rect visible;
        canvas->visible_rect(&visible);
        canvas->set_preferred_size(visible.width * zoom_x, visible.height * zoom_y);
    };
    auto const redraw_roll_tail = [this]() {
        draw_roll_graph();
        return true;
    };
    switch (static_cast<engine::gui::ViewEvent>(data->type)) {
    case engine::gui::ViewEvent::pressed: {
        if (source->has_identifier("create.button")) {
            accept_design();
            return true;
        }
        if (source->has_identifier("setup.button")) {
            open_setup();
            return true;
        }
        if (source->has_identifier("recent.button")) {
            choose_recent_design();
            return true;
        }
        if (source->has_identifier("clearpoints.button")) {
            clear_points();
            return true;
        }
        if (source->has_identifier("zoominx.button")) {
            if (zoom_x <= MAXIMUM_ZOOM) {
                zoom_x = zoom_x + 1;
            }
            apply_zoom();
            return true;
        }
        if (source->has_identifier("zoomoutx.button")) {
            if (zoom_x >= 2) {
                zoom_x = zoom_x - 1;
            }
            apply_zoom();
            return true;
        }
        if (source->has_identifier("zoominy.button")) {
            if (zoom_y <= MAXIMUM_ZOOM) {
                zoom_y = zoom_y + 1;
            }
            apply_zoom();
            return true;
        }
        if (source->has_identifier("zoomouty.button")) {
            if (zoom_y >= 2) {
                zoom_y = zoom_y - 1;
            }
            apply_zoom();
            return true;
        }
        if (source->has_identifier("load.button")) {
            load_design_file();
            return true;
        }
        if (source->has_identifier("save.button")) {
            save_design_file();
            return false;
        }
        return false;
    }
    case engine::gui::ViewEvent::mouse_down: {
        if (!source->has_identifier("graph.canvas")) {
            return false;
        }
        auto* const canvas = dynamic_cast<engine::gui::CanvasView*>(source);
        if (canvas == nullptr) {
            return true;
        }
        ASSERT(std::holds_alternative<std::int32_t>(data->first));

        ASSERT(std::holds_alternative<std::int32_t>(data->second));

        auto const x = std::get<std::int32_t>(data->first);
        auto const y = std::get<std::int32_t>(data->second);
        auto const bands = measure_bands(canvas);
        auto const action = data->argument;
        auto const in_vertical = y >= 0 && bands.canvas_width > x && bands.third > y;
        auto const in_lateral = inside_band(x, y, bands.canvas_width, bands.third, bands.double_third);
        auto const in_roll = inside_band(x, y, bands.canvas_width, bands.double_third, bands.canvas_height);
        auto const first_editable = static_cast<std::int64_t>(first_point_editable ^ 1);
        auto const margin = drag_margin;
        auto const insertable = [&]() { return x > bands.vertical.x + margin && x < bands.vertical.x + bands.width - margin; };
        if (action == 2) {
            if (x < 0) {
                return true;
            }
            if (in_vertical) {
                auto& points = design.vertical_points;
                auto const count = static_cast<std::int64_t>(points.size());
                Nearest nearest;
                if (count >= 3) {
                    nearest = nearest_point(Band::vertical, points, bands.vertical, 2, x, y, true);
                }
                if (nearest.index == -1) {
                    if (nearest.near_in_time) {
                        return true;
                    }
                    if (!insertable()) {
                        return true;
                    }
                    auto const point = vertical_point_from_pixel(&bands.vertical, x, y);
                    if (count >= INT32_MAX - 1) {
                        return true;
                    }
                    points.emplace_back(point);
                    rebuild_spline(0);
                    set_focus(static_cast<std::int32_t>(count), 1);
                    draw_vertical_graph();
                    evaluate_design(true);
                    return true;
                }
                if (nearest.index < dragged_vertical_point) {
                    dragged_vertical_point = dragged_vertical_point - 1;
                } else if (nearest.index == dragged_vertical_point) {
                    dragged_vertical_point = -1;
                }
                erase_point(points, nearest.index);
                rebuild_spline(0);
                if (focus_graph == ForceGraph::vertical) {
                    set_focus(-1, 0);
                }
                draw_vertical_graph();
                evaluate_design(true);
                return true;
            }
            if (in_lateral) {
                auto& points = design.lateral_points;
                auto const count = static_cast<std::int64_t>(points.size());
                Nearest nearest;
                if (count >= 3) {
                    nearest = nearest_point(Band::lateral, points, bands.lateral, 2, x, y, true);
                }
                if (nearest.index == -1) {
                    if (nearest.near_in_time) {
                        return true;
                    }
                    if (!insertable()) {
                        return true;
                    }
                    auto const point = lateral_point_from_pixel(&bands.lateral, x, y);
                    if (count >= INT32_MAX - 1) {
                        return true;
                    }
                    points.emplace_back(point);
                    rebuild_spline(1);
                    set_focus(static_cast<std::int32_t>(count), 2);
                    draw_lateral_graph();
                    evaluate_design(true);
                    return true;
                }
                if (nearest.index < dragged_lateral_point) {
                    dragged_lateral_point = dragged_lateral_point - 1;
                } else if (nearest.index == dragged_lateral_point) {
                    dragged_lateral_point = -1;
                }
                erase_point(points, nearest.index);
                rebuild_spline(1);
                if (focus_graph == ForceGraph::lateral) {
                    set_focus(-1, 0);
                }
                draw_lateral_graph();
                evaluate_design(true);
                return true;
            }
            if (!in_roll) {
                return true;
            }
            auto& points = design.roll_points;
            auto const count = static_cast<std::int64_t>(points.size());
            Nearest nearest;
            if (count >= 3) {
                nearest = nearest_point(Band::roll, points, bands.roll, 2, x, y, true);
            }
            if (nearest.index == -1) {
                if (nearest.near_in_time) {
                    return true;
                }
                if (!insertable()) {
                    return true;
                }
                auto const point = roll_point_from_pixel(&bands.roll, x, y);
                if (count >= INT32_MAX - 1) {
                    return true;
                }
                points.emplace_back(point);
                rebuild_spline(2);
                set_focus(static_cast<std::int32_t>(count), 3);
                draw_roll_graph();
                evaluate_design(true);
                return true;
            }
            if (nearest.index < dragged_roll_point) {
                dragged_roll_point = dragged_roll_point - 1;
            } else if (nearest.index == dragged_roll_point) {
                dragged_roll_point = -1;
            }
            erase_point(points, nearest.index);
            rebuild_spline(2);
            if (focus_graph == ForceGraph::roll) {
                set_focus(-1, 0);
            }
            draw_roll_graph();
            evaluate_design(true);
            return true;
        }
        if (action != 1) {
            return true;
        }
        dragged_vertical_point = -1;
        dragged_lateral_point = -1;
        dragged_roll_point = -1;
        if (x < 0) {
            return true;
        }
        if (in_vertical) {
            auto const& points = design.vertical_points;
            if (static_cast<std::int32_t>(first_editable) >= static_cast<std::int32_t>(points.size())) {
                dragged_vertical_point = -1;
                return true;
            }
            auto const nearest = nearest_point(Band::vertical, points, bands.vertical, first_editable, x, y, false);
            dragged_vertical_point = nearest.index;
            if (nearest.index == -1) {
                return true;
            }
            set_focus(nearest.index, 1);
            evaluate_design(true);
            return true;
        }
        if (in_lateral) {
            auto const& points = design.lateral_points;
            if (static_cast<std::int32_t>(first_editable) >= static_cast<std::int32_t>(points.size())) {
                dragged_lateral_point = -1;
                return true;
            }
            auto const nearest = nearest_point(Band::lateral, points, bands.lateral, first_editable, x, y, false);
            dragged_lateral_point = nearest.index;
            if (nearest.index == -1) {
                return true;
            }
            set_focus(nearest.index, 2);
            evaluate_design(true);
            return true;
        }
        if (!in_roll) {
            return true;
        }
        auto const& points = design.roll_points;
        if (static_cast<std::int32_t>(first_editable) >= static_cast<std::int32_t>(points.size())) {
            dragged_roll_point = -1;
            return true;
        }
        auto const nearest = nearest_point(Band::roll, points, bands.roll, first_editable, x, y, false);
        dragged_roll_point = nearest.index;
        if (nearest.index == -1) {
            return true;
        }
        set_focus(nearest.index, 3);
        evaluate_design(true);
        return true;
    }
    case engine::gui::ViewEvent::mouse_up: {
        if (!source->has_identifier("graph.canvas")) {
            return false;
        }
        if (data->argument == 1) {
            dragged_vertical_point = -1;
            dragged_lateral_point = -1;
            dragged_roll_point = -1;
        }
        return true;
    }
    case engine::gui::ViewEvent::mouse_moved: {
        if (!source->has_identifier("graph.canvas")) {
            return false;
        }
        auto* const canvas = dynamic_cast<engine::gui::CanvasView*>(source);
        if (canvas == nullptr) {
            return false;
        }
        ASSERT(std::holds_alternative<std::int32_t>(data->first));

        auto x = data->argument;
        auto y = std::get<std::int32_t>(data->first);
        auto const bands = measure_bands(canvas);
        auto const left = graph_left;
        auto const top = graph_top;
        auto const lateral_top = top + bands.third;
        auto const roll_top = top + bands.double_third;
        auto const clamp_x = [&]() {
            auto const upper = bands.width + left + ~drag_margin;
            auto const limited = x < upper ? x : upper;
            auto const lower = drag_margin + left;
            x = x > lower ? limited : lower;
        };
        auto const clamp_y = [&](std::int32_t band_top, std::int32_t band_height) {
            auto const bottom = band_height + band_top - 1;
            auto const limited = y < bottom ? y : bottom;
            y = y > band_top ? limited : band_top;
        };
        auto const pin_ends = [&](Points& points, std::int32_t dragged) {
            if (dragged == 1) {
                points[1].key = design.total_time;
            } else if (dragged == 0) {
                points[0].key = 0.0;
            }
        };
        auto const hover_double = [&]() {
            auto const offset = x - left;
            auto time = 0.0;
            if (bands.raw_width >= 1) {
                time = (static_cast<double>(offset) / static_cast<double>(bands.width)) * design.total_time;
            }
            show_time_information(time);
        };
        auto const hover_single = [&](std::int32_t offset) {
            auto time = 0.0;
            if (bands.raw_width >= 1) {
                time = design.total_time * static_cast<double>(static_cast<float>(offset) / static_cast<float>(bands.width));
            }
            show_time_information(time);
        };
        if (dragged_vertical_point != -1) {
            auto const index = dragged_vertical_point;
            clamp_x();
            clamp_y(top, bands.height);
            design.vertical_points[index] = vertical_point_from_pixel(&bands.vertical, x, y);
            pin_ends(design.vertical_points, dragged_vertical_point);
            rebuild_spline(0);
            draw_vertical_graph();
            update_focus_controls();
            evaluate_design(true);
        }
        if (x - left >= 0 && top <= y && left + bands.width > x && top + bands.height > y) {
            hover_double();
        }
        if (dragged_lateral_point != -1) {
            auto const index = dragged_lateral_point;
            clamp_x();
            clamp_y(lateral_top, bands.height);
            design.lateral_points[index] = lateral_point_from_pixel(&bands.lateral, x, y);
            pin_ends(design.lateral_points, dragged_lateral_point);
            rebuild_spline(1);
            draw_lateral_graph();
            update_focus_controls();
            evaluate_design(true);
        }
        if (x - left >= 0 && lateral_top <= y && left + bands.width > x && lateral_top + bands.height > y) {
            hover_single(x - left);
        }
        if (dragged_roll_point != -1) {
            auto const index = dragged_roll_point;
            clamp_x();
            clamp_y(roll_top, bands.roll_height);
            design.roll_points[index] = roll_point_from_pixel(&bands.roll, x, y);
            pin_ends(design.roll_points, dragged_roll_point);
            rebuild_spline(2);
            draw_roll_graph();
            update_focus_controls();
            evaluate_design(true);
        }
        if (x < 0) {
            return true;
        }
        if (inside_band(x, y, bands.canvas_width, bands.double_third, bands.canvas_height)) {
            hover_single(x - left);
        }
        return true;
    }
    case engine::gui::ViewEvent::boolean_value_changed: {
        if (!source->has_identifier("constantspeed.checkbox")) {
            return false;
        }
        auto const enabled = data->argument != 0;
        if (design.settings.constant_speed == enabled) {
            return true;
        }
        design.settings.constant_speed = enabled;
        rebuild_all_graphs();
        return true;
    }
    case engine::gui::ViewEvent::numeric_value_changed: {
        if (!source->has_identifier("transparency.slider")) {
            return false;
        }
        auto const value = engine::gui::object_event_number(data);
        design.settings.transparency = value > 0.0 ? static_cast<float>(value < 1.0 ? value : 1.0) : 0.0f;
        draw_vertical_graph();
        draw_lateral_graph();
        return redraw_roll_tail();
    }
    case engine::gui::ViewEvent::combo_selection_changed: {
        if (closed != 0) {
            return false;
        }
        if (!source->has_identifier("roll.combobox")) {
            return false;
        }
        auto const selection = data->argument;
        auto const absolute = selection == 1;
        if (design.settings.absolute_roll == absolute) {
            return true;
        }
        design.settings.absolute_roll = absolute;
        design.roll_points.clear();
        KeyValue const start = {.key = 0.0, .value = selection == 1 ? design.initial_absolute_roll : design.initial_relative_roll};
        design.roll_points.emplace_back(start);
        KeyValue const end = {.key = design.total_time, .value = 0.0};
        design.roll_points.emplace_back(end);
        if (focus_graph == ForceGraph::roll) {
            set_focus(-1, 0);
        }
        rebuild_all_graphs();
        return true;
    }
    case engine::gui::ViewEvent::edit_committed: {
        if (closed != 0) {
            return false;
        }
        if (source->has_identifier("totaltime.textfield")) {
            auto const previous = design.total_time;
            if (!transfer_data(true, "totaltime.textfield")) {
                return true;
            }
            if (previous != design.total_time) {
                auto changed = trim_points(design.vertical_points, design.total_time);
                changed = trim_points(design.lateral_points, design.total_time) || changed;
                changed = trim_points(design.roll_points, design.total_time) || changed;
                if (changed) {
                    set_focus(-1, 0);
                }
            }
            design.vertical_points[1].key = design.total_time;
            design.lateral_points[1].key = design.total_time;
            dragged_vertical_point = -1;
            dragged_lateral_point = -1;
            design.roll_points[1].key = design.total_time;
            dragged_roll_point = -1;
            rebuild_all_graphs();
            return true;
        }
        if (source->has_identifier("startspeed.textfield")) {
            if (!transfer_data(true, source->identifier.c_str())) {
                return true;
            }
            double lateral = 0.0;
            double vertical = 0.0;
            if (design.read_initial_accelerations(nullptr, nullptr, &vertical, &lateral, nullptr)) {
                design.set_initial_accelerations(vertical, lateral, design.initial_absolute_roll);
            }
            rebuild_all_graphs();
            return true;
        }
        if (source->has_identifier("samplingfreq.textfield")) {
            if (!transfer_data(true, source->identifier.c_str())) {
                return true;
            }
            rebuild_all_graphs();
            return true;
        }
        if (source->has_identifier("focustime.textfield")) {
            if (focus_point < 2 || focus_graph == ForceGraph::none || focus_fields_active == 0) {
                return false;
            }
            if (!transfer_data(true, source->identifier.c_str())) {
                return false;
            }
            auto const time = static_cast<float>(focus_time);
            auto const upper = static_cast<float>(design.total_time - 0.01);
            auto const limited = time < upper ? time : upper;
            focus_time = static_cast<double>(time > MINIMUM_FOCUS_TIME ? limited : MINIMUM_FOCUS_TIME);
            if (focus_graph == ForceGraph::roll) {
                design.roll_points[focus_point].key = focus_time;
                update_focus_controls();
                rebuild_spline(2);
                draw_roll_graph();
            } else if (focus_graph == ForceGraph::lateral) {
                design.lateral_points[focus_point].key = focus_time;
                update_focus_controls();
                rebuild_spline(1);
                draw_lateral_graph();
            } else if (focus_graph == ForceGraph::vertical) {
                design.vertical_points[focus_point].key = focus_time;
                update_focus_controls();
                rebuild_spline(0);
                draw_vertical_graph();
            }
            evaluate_design(true);
            return false;
        }
        if (source->has_identifier("focusdata.textfield")) {
            if (first_point_editable == 0) {
                if (focus_point < 1) {
                    return false;
                }
            } else if (focus_point < 0) {
                return false;
            }
            if (focus_graph == ForceGraph::none || focus_fields_active == 0) {
                return false;
            }
            if (!transfer_data(true, source->identifier.c_str())) {
                return false;
            }
            auto const& settings = design.settings;
            if (focus_graph == ForceGraph::roll) {
                auto const absolute = settings.absolute_roll;
                auto const minimum = absolute ? settings.minimum_absolute_roll : settings.minimum_relative_roll;
                auto const maximum = absolute ? settings.maximum_absolute_roll : settings.maximum_relative_roll;
                auto const limited = focus_value < maximum ? focus_value : maximum;
                design.roll_points[focus_point].value = (focus_value > minimum ? limited : minimum) * radians_per_degree;
                update_focus_controls();
                rebuild_spline(2);
                draw_roll_graph();
            } else if (focus_graph == ForceGraph::lateral) {
                auto const limited = focus_value < settings.maximum_horizontal_g_force ? focus_value : settings.maximum_horizontal_g_force;
                design.lateral_points[focus_point].value =
                    units::acceleration(focus_value > settings.minimum_horizontal_g_force ? limited : settings.minimum_horizontal_g_force);
                update_focus_controls();
                rebuild_spline(1);
                draw_lateral_graph();
            } else if (focus_graph == ForceGraph::vertical) {
                auto const limited = focus_value < settings.maximum_vertical_g_force ? focus_value : settings.maximum_vertical_g_force;
                design.vertical_points[focus_point].value =
                    units::acceleration(focus_value > settings.minimum_vertical_g_force ? limited : settings.minimum_vertical_g_force);
                update_focus_controls();
                rebuild_spline(0);
                draw_vertical_graph();
            }
            evaluate_design(true);
            return false;
        }
        return false;
    }
    case engine::gui::ViewEvent::canvas_resized: {
        if (!source->has_identifier("graph.canvas")) {
            return false;
        }
        rebuild_spline(0);
        draw_vertical_graph();
        rebuild_spline(1);
        draw_lateral_graph();
        rebuild_spline(2);
        return redraw_roll_tail();
    }
    default:
        return false;
    }
}

namespace {
struct KeyLess {
    bool operator()(KeyValue const& left, KeyValue const& right) const {
        return left.key < right.key;
    }
};

void sort_points(Points& points) {
    std::sort(points.begin(), points.end(), KeyLess{});
}

SplineInterpolationType spline_type_from_value(std::int32_t value) {
    auto const limited = value < 2 ? value : 2;
    return static_cast<SplineInterpolationType>(limited > 0 ? limited : 0);
}
}

void ForceVectorDesignerDialog::read_points(engine::XMLTagElement const* design, char const* tag, std::vector<engine::Spline::KeyValue>& points) {
    auto const* const container = design->find_tag_element(tag);
    if (container == nullptr) {
        return;
    }
    points.clear();
    auto iterator = container->tag_elements("p");
    for (;;) {
        auto const* const element = iterator.next();
        if (element == nullptr) {
            break;
        }
        KeyValue point;
        if (!element->get_double_attribute("x", point.key)) {
            continue;
        }
        if (!element->get_double_attribute("y", point.value)) {
            continue;
        }
        points.emplace_back(point);
    }
    sort_points(points);
    if (points.size() < 3) {
        return;
    }
    std::rotate(points.begin() + 1, points.end() - 1, points.end());
}

void ForceVectorDesignerDialog::write_points(engine::XMLTagElement* design, char const* tag, std::vector<engine::Spline::KeyValue> const& points) {
    auto* const container = design->add_tag_element(tag);
    Points sorted = points;
    sort_points(sorted);
    for (auto const& point : sorted) {
        auto* const element = container->add_tag_element("p");
        element->add_double_attribute("x", point.key);
        element->add_double_attribute("y", point.value);
    }
}

void ForceVectorDesignerDialog::load_design_file() {
    std::vector<engine::FilePath> chosen;
    engine::JobState job;
    bool accepted = false;
    {
        engine::FilePath directory;
        engine::gui::FileDialogFlag const flags{};
        accepted = choose_existing_files("Load Force Vector Design File", ".nl2fvd", "nolimits::browseforcevectordesignfile", &directory, "Force Vector Design File (*.nl2fvd)|*.nl2fvd||", &chosen, nullptr, &flags);
    }
    if (accepted) {
        engine::XMLDocumentScope scope;
        auto const& path = chosen[0];
        auto error = scope.document.load_path(path);
        if (error != nullptr) {
            job.add_error_object("Cannot open FVD file", error);
        } else {
            auto* const root = scope.document.root.get();
            if (root == nullptr || root->name != "root") {
                job.add_path_error_formatted(path, "no <root> tag found");
            } else {
                auto* const element = root->find_tag_element("nl2fvd");
                if (element == nullptr) {
                    job.add_path_error_formatted(path, "no <nl2fvd> tag found");
                } else {
                    auto* const setup = element->find_tag_element("setup");
                    if (setup != nullptr) {
                        double transparency_value;
                        if (setup->get_tag_double("transparency", transparency_value)) {
                            design.settings.transparency = static_cast<float>(transparency_value);
                        }
                        setup->get_tag_double("maxabsrolldeg", design.settings.maximum_absolute_roll);
                        setup->get_tag_double("minabsrolldeg", design.settings.minimum_absolute_roll);
                        setup->get_tag_double("maxrelrolldeg", design.settings.maximum_relative_roll);
                        setup->get_tag_double("minrelrolldeg", design.settings.minimum_relative_roll);
                        setup->get_tag_double("maxhorzg", design.settings.maximum_horizontal_g_force);
                        setup->get_tag_double("maxvertg", design.settings.maximum_vertical_g_force);
                        setup->get_tag_double("minhorzg", design.settings.minimum_horizontal_g_force);
                        setup->get_tag_double("minvertg", design.settings.minimum_vertical_g_force);
                        setup->get_tag_double("stallspeed", design.settings.stall_speed);
                        std::int32_t spline_type = 0;
                        setup->get_tag_int32("horzsplinetype", spline_type);
                        design.settings.horizontal_spline_type = spline_type_from_value(spline_type);
                        spline_type = 0;
                        setup->get_tag_int32("vertsplinetype", spline_type);
                        design.settings.vertical_spline_type = spline_type_from_value(spline_type);
                        spline_type = 0;
                        setup->get_tag_int32("rollsplinetype", spline_type);
                        design.settings.roll_spline_type = spline_type_from_value(spline_type);
                        setup->get_tag_int32("samplingfreq", design.settings.sampling_frequency);
                    }
                    element->get_tag_double("totaltime", design.total_time);
                    element->get_tag_double("startspeed", design.start_speed);
                    design.settings.constant_speed = false;
                    element->get_tag_bool("constantspeed", design.settings.constant_speed);
                    design.settings.absolute_roll = false;
                    element->get_tag_bool("absoluteroll", design.settings.absolute_roll);
                    read_points(element, "vertical", design.vertical_points);
                    read_points(element, "horizontal", design.lateral_points);
                    read_points(element, "roll", design.roll_points);
                    design.reset_samples();
                    focus_point = -1;
                    focus_graph = ForceGraph::none;
                    transfer_data(false, nullptr);
                    rebuild_all_graphs();
                }
            }
        }
    }
}

void ForceVectorDesignerDialog::save_design_file() {
    engine::JobState job;
    engine::FilePath result;
    bool accepted = false;
    {
        engine::FilePath directory;
        accepted = choose_file("Save Force Vector Design File", ".nl2fvd", "nolimits::browseforcevectordesignfile", &directory, "Force Vector Design File (*.nl2fvd)|*.nl2fvd||", &result, nullptr);
    }
    if (accepted) {
        engine::XMLDocumentScope scope;
        scope.document.latin1 = false;
        auto* const root = scope.document.create_root("root");
        auto* const element = root->add_tag_element("nl2fvd");
        auto* const setup = element->add_tag_element("setup");
        setup->add_tag_with_double("transparency", static_cast<double>(design.settings.transparency));
        setup->add_tag_with_double("maxabsrolldeg", design.settings.maximum_absolute_roll);
        setup->add_tag_with_double("minabsrolldeg", design.settings.minimum_absolute_roll);
        setup->add_tag_with_double("maxrelrolldeg", design.settings.maximum_relative_roll);
        setup->add_tag_with_double("minrelrolldeg", design.settings.minimum_relative_roll);
        setup->add_tag_with_double("maxhorzg", design.settings.maximum_horizontal_g_force);
        setup->add_tag_with_double("maxvertg", design.settings.maximum_vertical_g_force);
        setup->add_tag_with_double("minhorzg", design.settings.minimum_horizontal_g_force);
        setup->add_tag_with_double("minvertg", design.settings.minimum_vertical_g_force);
        setup->add_tag_with_double("stallspeed", design.settings.stall_speed);
        setup->add_tag_with_int32("horzsplinetype", static_cast<std::int32_t>(design.settings.horizontal_spline_type));
        setup->add_tag_with_int32("vertsplinetype", static_cast<std::int32_t>(design.settings.vertical_spline_type));
        setup->add_tag_with_int32("rollsplinetype", static_cast<std::int32_t>(design.settings.roll_spline_type));
        setup->add_tag_with_int32("samplingfreq", design.settings.sampling_frequency);
        element->add_tag_with_double("totaltime", design.total_time);
        element->add_tag_with_double("startspeed", design.start_speed);
        element->add_tag_with_bool("constantspeed", design.settings.constant_speed);
        element->add_tag_with_bool("absoluteroll", design.settings.absolute_roll);
        write_points(element, "vertical", design.vertical_points);
        write_points(element, "horizontal", design.lateral_points);
        write_points(element, "roll", design.roll_points);
        scope.document.format("  ");
        scope.document.save_with_backup(job, result, nullptr);
    }
}
}
