#pragma once

#include "engine/color.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_object.hpp"
#include "nolimits/settings.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine::gui {
struct ComboBoxView;
}

namespace nolimits {

struct PreferencesLimitsAndSpeeds {
    float positive_vertical_red_limit;
    float positive_vertical_yellow_limit;
    float positive_vertical_green_limit;
    float negative_vertical_green_limit;
    float negative_vertical_yellow_limit;
    float negative_vertical_red_limit;
    float lateral_red_limit;
    float lateral_yellow_limit;
    float lateral_green_limit;
    float radius_comb_size;
    float speed_comb_size;
    float vertical_comb_size;
    float horizontal_comb_size;
    float time_comb_size;
    std::array<float, 3> fly_speeds;
    bool smooth_g_force_colors;
};

struct EditorPreferencesDialog : engine::gui::Dialog {
    EditorPreferencesDialog();

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;
    void help_requested() override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;

    MouseWheelMode mouse_wheel_mode;
    std::int32_t undo_levels;
    std::uint16_t picking_area;
    std::uint8_t splitter_mode;
    float grid_size;
    engine::PackedColor editor_background_color;
    std::array<double, 2> minimum_vertex_distances;
    PreferencesLimitsAndSpeeds limits_and_speeds;

    void restore_common_defaults();
    void restore_g_force_limit_defaults();

private:
    template <std::size_t count>
    static void fill_combo_box(engine::gui::ComboBoxView* combo, std::array<char const*, count> const& texts, std::int32_t selected);
};


}
