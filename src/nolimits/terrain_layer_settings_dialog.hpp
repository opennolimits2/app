#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "nolimits/trapezoid_range.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine::gui {
struct DataExchange;
struct GUIObject;
struct ObjectEventData;
struct View;
}

namespace nolimits {
struct MultiBrowserDialog;

struct TerrainLayerSettingsDialog : engine::gui::Dialog {
    TerrainLayerSettingsDialog();

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;
    bool handle_pressed(engine::gui::GUIObject* source) override;
    void help_requested() override;
    bool handle_action(engine::gui::View* view) override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;
    bool confirm_close(engine::gui::DialogResult reason) override;

    std::string name;
    std::string description;
    std::array<engine::FilePath, 4> textures;
    std::array<double, 4> texture_repeats = {};
    bool autopaint = false;
    TrapezoidRange height_trapezoid;
    TrapezoidRange slope_trapezoid;
    float coverage = 0.0f;
    float noise = 0.0f;
    float noise_detail = 1.0f;
    float noise_contrast = 0.0f;
    float noise_bias = 0.0f;
    float height_map_scale = 2.2f;
    std::int32_t bump_mode = 0;
    bool detail_enabled = false;
    bool bump_enabled = false;
    engine::FilePath detail_mask_texture;
    std::int32_t detail_mode = 0;
    float detail_fade_start = 20.0f;
    float detail_fade_end = 200.0f;
    std::vector<engine::FilePath> footstep_sounds;
    engine::FilePath autoplant_object;
    std::array<double, 4> texture_sizes_shown = {};
    std::array<double, 4> texture_sizes_edited = {};
    std::array<double, 4> repeats_original = {};
    bool controls_ready = false;

    void update_autopaint_controls();
    void update_texture_controls(bool changed_by_user);
    void show_texture_image(char const* field, char const* image);
    void update_coverage_label();
    void update_noise_label();
    void update_noise_detail_label();
    void update_noise_bias_label();
    void browse_texture(char const* field, char const* image);
    void browse_footstep_sounds();
    void browse_autoplant_object();
    void show_autoplant_object(engine::FilePath const& object);

private:
    template <typename Text>
    void show_slider_percent(char const* slider_name, char const* label_name, Text format_value);
};

}
