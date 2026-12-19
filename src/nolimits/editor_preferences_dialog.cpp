#include "nolimits/editor_preferences_dialog.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/list_item.hpp"
#include "engine/gui/text_field_view.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/settings.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
namespace {
constexpr auto MOUSE_WHEEL_TEXTS = std::to_array<char const*>({"Zoom In/Out", "Scroll"});
constexpr auto VIEW_LAYOUT_TEXTS = std::to_array<char const*>({"Single view", "Double view L/R", "Double view T/B", "Triple view T/BB",
                                                                "Triple view L/RR", "Triple view TT/B", "Triple view LL/R", "Quad view"});
constexpr std::int32_t PICKING_AREA_MINIMUM = 1;
constexpr std::int32_t PICKING_AREA_MAXIMUM = 0x64;
constexpr std::int32_t UNDO_LEVELS_MAXIMUM = 1000000;
constexpr std::int32_t DEFAULT_UNDO_LEVELS = 20;
constexpr auto DEFAULT_BACKGROUND_COLOR = std::uint32_t{0xff41342c};
constexpr auto VERTEX_DISTANCE_MINIMUM = 0.5;
constexpr auto VERTEX_DISTANCE_MAXIMUM = 20.0;
constexpr double FLY_SPEED_MINIMUM = 0.01f;
constexpr auto FLY_SPEED_MAXIMUM = 100.0;
constexpr auto DEFAULT_PICKING_AREA = std::uint16_t{10};
constexpr auto DEFAULT_FLY_SPEEDS = std::array{20.0f, 40.0f};
constexpr auto DEFAULT_LIMITS = std::array{5.5f, 4.5f, 1.0f, 0.0f, -1.5f, -2.0f, 2.0f, 1.5f};

}

template <std::size_t count>
void EditorPreferencesDialog::fill_combo_box(engine::gui::ComboBoxView* combo, std::array<char const*, count> const& texts, std::int32_t selected) {
    combo->clear_items(false);
    for (auto const* text : texts) {
        combo->insert_item(engine::gui::create_list_item(text), false);
    }
    combo->select_item(selected, true);
}

EditorPreferencesDialog::EditorPreferencesDialog() {
    mouse_wheel_mode = MouseWheelMode::zoom;
    splitter_mode = 0;
    picking_area = 0;
    undo_levels = 0;
    grid_size = 0.0f;
    engine::FilePath const layout_path("base:data/gui/editor/preferenceswindow.xml");
    load_path(layout_path, true);
}

void EditorPreferencesDialog::update_controls() {
    Dialog::update_controls();
    auto combo = find_combo_box_view("mousewheel.combobox");
    if (combo.get() != nullptr) {
        fill_combo_box(combo.get(), MOUSE_WHEEL_TEXTS, static_cast<std::int32_t>(mouse_wheel_mode));
    }
    combo = find_combo_box_view("viewlayout.combobox");
    if (combo.get() != nullptr) {
        fill_combo_box(combo.get(), VIEW_LAYOUT_TEXTS, splitter_mode);
    }
    auto field = find_text_field_view("pickingarea.textfield");
    if (field.get() != nullptr) {
        field->set_integer_range(PICKING_AREA_MINIMUM, PICKING_AREA_MAXIMUM);
    }
    field = find_text_field_view("undolevels.textfield");
    if (field.get() != nullptr) {
        field->set_integer_range(0, UNDO_LEVELS_MAXIMUM);
    }
}

void EditorPreferencesDialog::exchange_data(engine::gui::DataExchange* exchange) {
    using namespace engine::gui;
    exchange->color("background.colorfield", &editor_background_color.channels);
    auto mouse_wheel = static_cast<std::int32_t>(mouse_wheel_mode);
    exchange->integer("mousewheel.combobox", &mouse_wheel);
    mouse_wheel_mode = static_cast<MouseWheelMode>(mouse_wheel);
    exchange->byte("viewlayout.combobox", &splitter_mode);
    exchange->short_value("pickingarea.textfield", &picking_area);
    exchange->integer("undolevels.textfield", &undo_levels);
    exchange->converted_float("gridsize.textfield", &grid_size, unit_system().get()->distance_converter());
    {
        auto const minimum = unit_system().get()->length_to_unit(0x1.0624dep-10);
        auto const maximum = unit_system().get()->length_to_unit(1000.0);
        exchange->validate_number_range_effect("gridsize.textfield", minimum, maximum);
    }
    exchange->set_label_text("gridsizeunit.label", unit_system().get()->length_unit_name());
    exchange->float_value("radiuscombsize.slider", &limits_and_speeds.radius_comb_size);
    exchange->float_value("speedcombsize.slider", &limits_and_speeds.speed_comb_size);
    exchange->float_value("vertgforcecombsize.slider", &limits_and_speeds.vertical_comb_size);
    exchange->float_value("horzgforcecombsize.slider", &limits_and_speeds.horizontal_comb_size);
    exchange->float_value("timecombsize.slider", &limits_and_speeds.time_comb_size);
    exchange->converted_double("formulaelementminvertexdist.textfield", &minimum_vertex_distances[0],
                               unit_system().get()->distance_converter());
    {
        auto const minimum = unit_system().get()->length_to_unit(VERTEX_DISTANCE_MINIMUM);
        auto const maximum = unit_system().get()->length_to_unit(VERTEX_DISTANCE_MAXIMUM);
        exchange->validate_number_range_effect("formulaelementminvertexdist.textfield", minimum, maximum);
    }
    exchange->set_label_text("formulaelementminvertexdistunit.label", unit_system().get()->length_unit_name());
    exchange->converted_double("forcevectorminvertexdist.textfield", &minimum_vertex_distances[1],
                               unit_system().get()->distance_converter());
    {
        auto const minimum = unit_system().get()->length_to_unit(VERTEX_DISTANCE_MINIMUM);
        auto const maximum = unit_system().get()->length_to_unit(VERTEX_DISTANCE_MAXIMUM);
        exchange->validate_number_range_effect("forcevectorminvertexdist.textfield", minimum, maximum);
    }
    exchange->set_label_text("forcevectorminvertexdistunit.label", unit_system().get()->length_unit_name());
    exchange->float_value("posvertgforceredlimit.textfield", &limits_and_speeds.positive_vertical_red_limit);
    exchange->float_value("posvertgforceyellowlimit.textfield", &limits_and_speeds.positive_vertical_yellow_limit);
    exchange->float_value("posvertgforcegreenlimit.textfield", &limits_and_speeds.positive_vertical_green_limit);
    exchange->float_value("negvertgforcegreenlimit.textfield", &limits_and_speeds.negative_vertical_green_limit);
    exchange->float_value("negvertgforceyellowlimit.textfield", &limits_and_speeds.negative_vertical_yellow_limit);
    exchange->float_value("negvertgforceredlimit.textfield", &limits_and_speeds.negative_vertical_red_limit);
    exchange->float_value("latgforceredlimit.textfield", &limits_and_speeds.lateral_red_limit);
    exchange->float_value("latgforceyellowlimit.textfield", &limits_and_speeds.lateral_yellow_limit);
    exchange->float_value("latgforcegreenlimit.textfield", &limits_and_speeds.lateral_green_limit);
    exchange->check_box("smoothgforcecolors.checkbox", &limits_and_speeds.smooth_g_force_colors);
    exchange->converted_float("flyspeed0.textfield", &limits_and_speeds.fly_speeds[0], unit_system().get()->speed_converter());
    {
        auto const minimum = unit_system().get()->speed_to_unit(FLY_SPEED_MINIMUM);
        auto const maximum = unit_system().get()->speed_to_unit(FLY_SPEED_MAXIMUM);
        exchange->validate_number_range_effect("flyspeed0.textfield", minimum, maximum);
    }
    exchange->set_label_text("flyspeed0unit.label", unit_system().get()->speed_unit_name());
    exchange->converted_float("flyspeed1.textfield", &limits_and_speeds.fly_speeds[1], unit_system().get()->speed_converter());
    {
        auto const minimum = unit_system().get()->speed_to_unit(FLY_SPEED_MINIMUM);
        auto const maximum = unit_system().get()->speed_to_unit(FLY_SPEED_MAXIMUM);
        exchange->validate_number_range_effect("flyspeed1.textfield", minimum, maximum);
    }
    exchange->set_label_text("flyspeed1unit.label", unit_system().get()->speed_unit_name());
    exchange->converted_float("flyspeed2.textfield", &limits_and_speeds.fly_speeds[2], unit_system().get()->speed_converter());
    {
        auto const minimum = unit_system().get()->speed_to_unit(FLY_SPEED_MINIMUM);
        auto const maximum = unit_system().get()->speed_to_unit(FLY_SPEED_MAXIMUM);
        exchange->validate_number_range_effect("flyspeed2.textfield", minimum, maximum);
    }
    exchange->set_label_text("flyspeed2unit.label", unit_system().get()->speed_unit_name());
}

void EditorPreferencesDialog::restore_common_defaults() {
    editor_background_color.channels = DEFAULT_BACKGROUND_COLOR;
    grid_size = 1.0f;
    picking_area = DEFAULT_PICKING_AREA;
    undo_levels = DEFAULT_UNDO_LEVELS;
    mouse_wheel_mode = MouseWheelMode::zoom;
    limits_and_speeds.fly_speeds[0] = DEFAULT_FLY_SPEEDS[0];
    limits_and_speeds.fly_speeds[1] = DEFAULT_FLY_SPEEDS[1];
    limits_and_speeds.fly_speeds[2] = 10.0f;
    transfer_data(false, nullptr);
}

void EditorPreferencesDialog::restore_g_force_limit_defaults() {
    limits_and_speeds.positive_vertical_red_limit = DEFAULT_LIMITS[0];
    limits_and_speeds.positive_vertical_yellow_limit = DEFAULT_LIMITS[1];
    limits_and_speeds.positive_vertical_green_limit = DEFAULT_LIMITS[2];
    limits_and_speeds.negative_vertical_green_limit = DEFAULT_LIMITS[3];
    limits_and_speeds.negative_vertical_yellow_limit = DEFAULT_LIMITS[4];
    limits_and_speeds.negative_vertical_red_limit = DEFAULT_LIMITS[5];
    limits_and_speeds.lateral_red_limit = DEFAULT_LIMITS[6];
    limits_and_speeds.lateral_yellow_limit = DEFAULT_LIMITS[7];
    limits_and_speeds.lateral_green_limit = 0.0f;
    auto& transferred = *this;
    transferred.transfer_data(false, "posvertgforceredlimit.textfield");
    transferred.transfer_data(false, "posvertgforceyellowlimit.textfield");
    transferred.transfer_data(false, "posvertgforcegreenlimit.textfield");
    transferred.transfer_data(false, "negvertgforcegreenlimit.textfield");
    transferred.transfer_data(false, "negvertgforceyellowlimit.textfield");
    transferred.transfer_data(false, "negvertgforceredlimit.textfield");
    transferred.transfer_data(false, "latgforceredlimit.textfield");
    transferred.transfer_data(false, "latgforceyellowlimit.textfield");
    transferred.transfer_data(false, "latgforcegreenlimit.textfield");
}

void EditorPreferencesDialog::help_requested() {
    HelpBrowser::open_page("pages/editorpreferences.html");
}

bool EditorPreferencesDialog::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (data->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::pressed)) {
        return false;
    }
    if (source->has_identifier("setgforcelimitsdefaults.button")) {
        restore_g_force_limit_defaults();
        return true;
    }
    if (source->has_identifier("commondefaults.button")) {
        restore_common_defaults();
        return true;
    }
    return false;
}

}
