#pragma once

#include "engine/gui/gui_dialog.hpp"
#include "nolimits/terrain_layer_values.hpp"
#include "nolimits/water_texture_settings.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine::gui {
struct DataExchange;
struct GUIObject;
struct ObjectEventData;
struct View;
}

namespace nolimits {
struct TerrainSettingsDialog : engine::gui::Dialog {
    TerrainSettingsDialog();

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;
    bool handle_pressed(engine::gui::GUIObject* source) override;
    void help_requested() override;
    bool handle_action(engine::gui::View* view) override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;
    bool confirm_close(engine::gui::DialogResult reason) override;

    std::array<TerrainLayerValues, 8> layers;
    std::int32_t layer_count;
    WaterTextureSettings water;
    std::array<double, 2> water_repeats_original = {};
    std::array<double, 2> water_texture_sizes_shown = {};
    std::array<double, 2> water_texture_sizes_edited = {};

    void refresh_layer_list(bool rebuild);
    std::int32_t selected_layer_index();
    void show_water_image(char const* field, char const* image);
    void remove_layer();
    void edit_layer();
    void move_layer(std::int32_t direction);
    void browse_water_texture(char const* field, char const* image);
    void load_layers_setup();
    void save_layers_setup();
    void load_layer();
    void save_layer();
    void load_water_setup();
    void save_water_setup();
};

}
