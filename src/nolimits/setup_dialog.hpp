#pragma once

#include "engine/display_mode.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_rect_element_object.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/settings_command.hpp"
#include "nolimits/settings.hpp"
#include "engine/sizei.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <typeinfo>
#include <vector>

namespace nolimits {
struct EntryHit;

void exchange_vr_comfort_settings(engine::gui::DataExchange* exchange, Settings* settings);

struct RenderScaleChoice {
    char const* name = nullptr;
    std::uint8_t percent = 100;
};

inline constexpr std::array<RenderScaleChoice, 3> RENDER_SCALE_CHOICES = {{
    {.name = "Full Resolution", .percent = 100},
    {.name = "75% Resolution", .percent = 75},
    {.name = "Half Resolution", .percent = 50},
}};

struct SetupOption {
    std::string name;
    std::uint8_t value = 0;
    bool is_default = false;
};

struct SetupValueMapping {
    std::uint8_t value = 0;
    std::uint8_t mapped_value = 0;
};

struct SetupOptionList {
    std::vector<SetupOption> options;
    std::vector<SetupValueMapping> mappings;

    std::uint8_t mapped_value(std::uint8_t value) const;
    std::int32_t index_from_value(std::uint8_t value) const;
    std::uint8_t value_at(std::int32_t index) const;
    template <typename Value>
    void add_option(char const* name, Value value, bool is_default);
    template <typename Value>
    void exchange(engine::gui::DataExchange* exchange, char const* name, Value& value) const;
};

inline SetupOption& add_option(std::vector<SetupOption>& options, char const* name, std::uint8_t value, bool is_default) {
    auto& option = options.emplace_back();
    option.name.assign(name);
    option.value = value;
    option.is_default = is_default;
    return option;
}

struct SetupFrameRateOption {
    std::string name;
    std::int32_t value = 0;
    bool is_default = false;
};

struct SetupFrameRateMapping {
    std::int32_t value = 0;
    std::int32_t mapped_value = 0;
};

struct SetupFrameRateList {
    std::vector<SetupFrameRateOption> options;
    std::vector<SetupFrameRateMapping> mappings;

    std::int32_t mapped_value(std::int32_t value) const;
    std::int32_t index_from_value(std::int32_t value) const;
    std::int32_t value_at(std::int32_t index) const;
    void add_frame_rate(char const* name, std::int32_t value, bool is_default);
};

enum class VideoExportPresetId {
    custom = 0,
    dvd_pal_25p_4_3 = 1,
    dvd_pal_50i_4_3 = 2,
    dvd_pal_25p_16_9 = 3,
    dvd_pal_50i_16_9 = 4,
    dvd_ntsc_30p_4_3 = 5,
    dvd_ntsc_60i_4_3 = 6,
    dvd_ntsc_30p_16_9 = 7,
    dvd_ntsc_60i_16_9 = 8,
    hd_720_24p = 9,
    hd_720_25p = 10,
    hd_720_30p = 11,
    hd_1080_24p = 12,
    hd_1080_25p = 13,
    hd_1080_30p = 14,
    hd_1080_50p = 15,
    hd_1080_60p = 16,
    wqhd_1440_24p = 17,
    wqhd_1440_25p = 18,
    wqhd_1440_30p = 19,
    uhd_2160_24p = 20,
    uhd_2160_25p = 21,
    uhd_2160_30p = 22,
    equirectangular_very_low = 23,
    equirectangular_low = 24,
    equirectangular_normal = 25,
    equirectangular_high = 26,
    equirectangular_ultra = 27,
};

struct VideoExportPreset {
    std::string name;
    std::int32_t width = 0;
    std::int32_t height = 0;
    float aspect = 0.0f;
    std::int32_t frame_rate = 0;
    VideoInterlaceMode interlace = VideoInterlaceMode::progressive;
    VideoExportType video_type = VideoExportType::standard_2d;
    bool high_resolution = false;

    void assign_size(std::int32_t new_width, std::int32_t new_height);
    void assign_dvd(char const* new_name, std::int32_t new_height, VideoInterlaceMode new_interlace, float new_aspect, std::int32_t new_frame_rate);
    void assign_high_definition(char const* new_name, std::int32_t new_width, std::int32_t new_height, bool new_high_resolution);
    void assign_equirectangular(char const* new_name, std::int32_t new_width, std::int32_t new_height);
    void append_frame_rate(char const* suffix, std::int32_t new_frame_rate);
    void append_high_definition_frame_rate(VideoExportPresetId preset_index);
};

VideoExportPreset video_export_preset(VideoExportPresetId preset);

struct KeySettingEntry {
    std::string name;
    std::string input_text;
    std::uint8_t alternative_code = 0;
    std::uint8_t second_alternative_code = 0;
    std::uint8_t key = 0;
    std::uint8_t second_key = 0;
    MouseButton button = MouseButton::none;
    std::int32_t command_index = 0;
    bool assignable = false;
    bool second_input_enabled = false;
    std::array<std::uint8_t, 0x3> enabled_flags{};
    engine::gui::Rect row;
    engine::gui::Rect cell;
};

enum class SetupFolderKind {
    video_export_output,
    picture_export_output,
    extra_dev_data,
};

struct SetupDialog : engine::gui::Dialog {
    SetupDialog(std::vector<std::uint64_t> const* fullscreen_mode_source, std::vector<engine::gui::Size> const* window_size_source);
    ~SetupDialog() override;

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;
    bool handle_pressed(engine::gui::GUIObject* source) override;
    void help_requested() override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;
    bool confirm_close(engine::gui::DialogResult reason) override;

    Settings settings;
    std::vector<std::uint64_t> fullscreen_modes;
    std::vector<engine::Sizei> window_sizes;
    std::vector<AntialiasingMode> antialiasing_levels;
    std::int32_t video_export_preset_index = 0;
    std::int32_t fullscreen_mode_index = 0;
    std::int32_t window_size_index = 0;
    bool assigning_key = false;
    bool events_enabled = false;
    std::array<VideoExportFormat, 5> video_export_format_order;
    SetupOptionList hrtf_options;
    SetupOptionList gui_theme_options;
    SetupOptionList smooth_scrolling_options;
    SetupOptionList gui_scale_options;
    SetupOptionList errors_and_warnings_options;
    SetupOptionList graphics_api_options;
    SetupFrameRateList video_export_frame_rate_options;

    void fill_key_table();
    void refresh_controls();
    bool antialiasing_description(AntialiasingMode level, std::string* name, std::string* description);
    void update_video_export_controls();
    void update_hrtf_controls(bool enabled);
    void choose_folder(SetupFolderKind kind);
    void update_jpeg_quality_label(float quality);
    void read_sound_device();
    void select_display_mode(WindowDisplayMode mode);
    void select_antialiasing(std::int32_t index);
    void select_resolution(std::int32_t index);
    void read_aspect_ratio();
    void read_video_export_interlacing();
    void read_video_export_frame_rate();
    static void configure_vr_comfort_controls(engine::gui::Dialog* dialog);

private:
    template <typename Value>
    void configure_slider(char const* identifier, std::int32_t maximum, Value& value);
};

void list_sound_devices(std::vector<std::string>* devices);
bool choose_folder_dialog(char const* title, char const* identifier, engine::FilePath const* initial, engine::FilePath* result);
bool telemetry_server_set_by_command_line();
bool telemetry_server_enabled_by_command_line();
std::uint16_t telemetry_server_port_by_command_line();

constexpr auto DEFAULT_SOUND_DEVICE = "<default>";

}
