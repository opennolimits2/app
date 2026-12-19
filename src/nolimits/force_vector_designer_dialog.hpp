#pragma once

#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/spline.hpp"
#include "nolimits/force_vector_design_element.hpp"
#include "nolimits/settings.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {

struct XMLTagElement;

}

namespace nolimits {
struct Bands;
struct Nearest;

struct RecentForceVectorDesign {
    double start_speed;
    double total_time;
    std::vector<engine::Spline::KeyValue> vertical_points;
    std::vector<engine::Spline::KeyValue> lateral_points;
    std::vector<engine::Spline::KeyValue> roll_points;
    FvdSettings settings;
};

enum class ForceGraph {
    none = 0,
    vertical = 1,
    lateral = 2,
    roll = 3,
};

struct ForceVectorDesignerDialog : engine::gui::Dialog {
    ForceVectorDesignerDialog();
    ~ForceVectorDesignerDialog() override;

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;
    void help_requested() override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;
    bool confirm_close(engine::gui::DialogResult reason) override;

    ForceVectorDesignElement design;
    std::int32_t pick_distance_squared;
    std::int32_t drag_margin;
    std::int32_t selected_marker_size;
    std::int32_t marker_size;
    std::int32_t graph_top;
    std::int32_t graph_left;
    std::int32_t graph_bottom;
    std::int32_t graph_right;
    std::int32_t dragged_vertical_point;
    std::int32_t dragged_lateral_point;
    std::int32_t dragged_roll_point;
    std::int32_t zoom_x;
    std::int32_t zoom_y;
    std::int32_t focus_point;
    ForceGraph focus_graph;
    double focus_time;
    double focus_value;
    bool first_point_editable;
    bool closed;
    bool focus_fields_active;
    std::int32_t recent_count;
    std::array<RecentForceVectorDesign, 10> recent_designs;

    void rebuild_spline(std::size_t graph);
    void rebuild_all_graphs();
    void accept_design();
    void open_setup();
    void choose_recent_design();
    void clear_points();
    void load_design_file();
    void save_design_file();
    void draw_vertical_graph();
    void draw_lateral_graph();
    void draw_roll_graph();
    void set_focus(std::int32_t point, std::int32_t graph);
    void update_focus_controls();
    void evaluate_design(bool refresh_start);
    engine::Spline::KeyValue vertical_point_from_pixel(engine::gui::Rect const* area, std::int32_t x, std::int32_t y) const;
    engine::Spline::KeyValue lateral_point_from_pixel(engine::gui::Rect const* area, std::int32_t x, std::int32_t y) const;
    engine::Spline::KeyValue roll_point_from_pixel(engine::gui::Rect const* area, std::int32_t x, std::int32_t y) const;
    void show_time_information(double time);
    void draw_force_grid(std::int32_t lateral, engine::gui::Graphics* graphics, engine::gui::Rect const* background, engine::gui::Rect const* area);
    void draw_roll_grid(engine::gui::Graphics* graphics, engine::gui::Rect const* background, engine::gui::Rect const* area);
    void settings_remembered();
    void settings_restored();
    void draw_force_band(std::int32_t band_index);
    enum class Band {
        vertical,
        lateral,
        roll,
    };

    Nearest nearest_point(Band band, std::vector<engine::Spline::KeyValue> const& points, engine::gui::Rect const& area, std::int64_t first_index, std::int32_t x, std::int32_t y, bool track_time) const;
    Bands measure_bands(engine::gui::CanvasView const* canvas) const;

    double pixel_offset(Band band, double value, double height) const;
    static void read_points(engine::XMLTagElement const* design, char const* tag, std::vector<engine::Spline::KeyValue>& points);
    static void write_points(engine::XMLTagElement* design, char const* tag, std::vector<engine::Spline::KeyValue> const& points);

private:
    static void erase_point(std::vector<engine::Spline::KeyValue>& points, std::int32_t index);
    static bool trim_points(std::vector<engine::Spline::KeyValue>& points, double total_time);
    static bool inside_band(std::int32_t x, std::int32_t y, std::int32_t canvas_width, std::int32_t band_top, std::int32_t band_bottom);
};
}
