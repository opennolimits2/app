#pragma once

#include "engine/color.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/gui_splitter.hpp"
#include "engine/mouse_button.hpp"
#include "engine/renderer_backend.hpp"
#include "engine/window_state.hpp"
#include "nolimits/aspect_ratio.hpp"
#include "nolimits/edit_view_draw_options.hpp"
#include "nolimits/settings_command_list.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {
struct JobState;
struct Properties;
enum class HrtfMode : std::uint8_t;
}

namespace nolimits {
using engine::MouseButton;

enum class MessageWindowPolicy {
    all = 0,
    no_package_warnings = 1,
    no_package_messages = 2,
};

enum class SplineInterpolationType {
    linear = 0,
    hermite = 1,
    natural_cubic = 2,
};

enum class EditorViewType {
    top = 0,
    front = 1,
    back = 2,
    left = 3,
    right = 4,
    perspective = 5,
    track = 6,
};

enum class SplineViewMode {
    none = 0,
    spline = 1,
    blocks = 2,
    radius_comb_xy = 3,
    radius_comb_single = 4,
    speed_comb = 5,
    g_force_comb = 6,
    time_comb = 7,
};

enum class TextureResolution {
    very_low = 0,
    low = 1,
    medium = 2,
    high = 3,
};

enum class WindowDisplayMode {
    window = 0,
    borderless_fullscreen = 1,
    exclusive_fullscreen = 2,
};

enum class AntialiasingMode {
    off = 0,
    smaa_1x = 1,
    msaa_2x = 2,
    msaa_4x = 3,
    msaa_8x = 4,
    smaa_temporal_2x = 5,
    taa_and_smaa = 6,
};

enum class VideoExportFormat {
    avi_raw = 0,
    mov_raw = 1,
    mov_png = 2,
    mov_yuv_422 = 3,
    avi_jpeg = 4,
};

enum class VideoInterlaceMode {
    progressive = 0,
    lower_field_first = 1,
    upper_field_first = 2,
};

enum class VideoExportType {
    standard_2d = 0,
    equirectangular_360 = 1,
};

enum class MouseWheelMode {
    zoom = 0,
    scroll = 1,
};

enum class SmoothScrolling {
    off = 0,
    low = 1,
    medium = 2,
    high = 3,
};

enum class GuiTheme {
    light = 0,
    dark = 1,
    automatic = 2,
};

enum class PosterQuality {
    off = 0,
    high = 1,
    medium = 2,
    low = 3,
};

enum class BackgroundQuality {
    low = 0,
    medium = 1,
    high = 2,
};

enum class LightShaftQuality {
    low = 0,
    medium = 1,
    high = 2,
};

enum class LevelOfDetailDistance {
    very_near = 0,
    near = 1,
    normal = 2,
    far = 3,
    very_far = 4,
};

struct DefaultPath {
    std::string name;
    engine::FilePath path;
};

struct FvdSettings {
    double stall_speed = 0;
    double minimum_vertical_g_force = 0;
    double maximum_vertical_g_force = 0;
    double minimum_horizontal_g_force = 0;
    double maximum_horizontal_g_force = 0;
    double minimum_relative_roll = 0;
    double maximum_relative_roll = 0;
    double minimum_absolute_roll = 0;
    double maximum_absolute_roll = 0;
    std::int32_t sampling_frequency = 0;
    float transparency = 0;
    SplineInterpolationType vertical_spline_type = SplineInterpolationType::linear;
    SplineInterpolationType horizontal_spline_type = SplineInterpolationType::linear;
    SplineInterpolationType roll_spline_type = SplineInterpolationType::linear;
    bool absolute_roll = false;
    bool constant_speed = false;

    void reset();
};

struct EditViewSettings {
    EditViewDrawOptions draw;
    float field_of_view_y = 60.0f;
    EditorViewType mode = EditorViewType::top;
    SplineViewMode spline_view_mode = SplineViewMode::spline;
    bool grid = true;
    bool snap = false;
    bool local = false;
};

struct Settings {
    std::vector<engine::FilePath> files_to_delete;
    SettingsCommandList command_list;
    std::string language;
    std::string openal_device;
    engine::FilePath screenshot_path;
    engine::FilePath video_export_path;
    engine::FilePath development_data_path;
    std::vector<DefaultPath> default_paths;
    FvdSettings fvd;
    std::int64_t auto_check_for_updates_last_time = 0;
    double formula_element_minimum_vertex_distance = 0;
    double force_vector_minimum_vertex_distance = 0;
    engine::HrtfMode sound_hrtf{};
    engine::HrtfMode sound_hrtf_vr{};
    std::uint16_t sound_volume = 0;
    std::uint16_t music_volume = 0;
    bool sound_eax = false;
    VideoExportFormat video_export_format = VideoExportFormat::avi_raw;
    std::int32_t video_export_frame_rate = 0;
    VideoInterlaceMode video_export_interlace = VideoInterlaceMode::progressive;
    VideoExportType video_export_type = VideoExportType::standard_2d;
    std::int32_t video_export_width = 0;
    std::int32_t video_export_height = 0;
    float video_export_aspect = 0;
    float video_export_jpeg_quality = 0;
    float video_export_motion_blur_exposure = 0;
    std::int32_t video_export_motion_blur_samples = 0;
    bool video_export_motion_blur = false;
    bool high_lod_video_export = false;
    std::int32_t width = 0;
    std::int32_t height = 0;
    std::int32_t bits_per_pixel = 0;
    std::int32_t refresh_rate = 0;
    std::int32_t limit_frame_rate_fps = 0;
    float depth_of_field_intensity = 0;
    float depth_of_field_manual_distance = 0;
    std::uint16_t cube_screenshot_maximum_size = 0;
    std::uint16_t cube_screenshot_filter_passes = 0;
    std::array<EditViewSettings, 4> edit_views;
    float grid_size = 0;
    engine::PackedColor editor_background_color;
    float snap_angle = 0;
    double snap_distance = 0;
    std::int32_t window_x = 0;
    std::int32_t window_y = 0;
    std::int32_t window_width = 0;
    std::int32_t window_height = 0;
    float day_cycle_length = 0;
    float latitude = 0;
    float longitude = 0;
    float positive_vertical_g_force_red_limit = 0;
    float positive_vertical_g_force_yellow_limit = 0;
    float positive_vertical_g_force_green_limit = 0;
    float negative_vertical_g_force_green_limit = 0;
    float negative_vertical_g_force_yellow_limit = 0;
    float negative_vertical_g_force_red_limit = 0;
    float lateral_g_force_red_limit = 0;
    float lateral_g_force_yellow_limit = 0;
    float lateral_g_force_green_limit = 0;
    float radius_comb_size = 0;
    float speed_comb_size = 0;
    float vertical_g_force_comb_size = 0;
    float horizontal_g_force_comb_size = 0;
    float time_comb_size = 0;
    float fly_speed = 0;
    float fast_fly_speed = 0;
    float slow_fly_speed = 0;
    bool smooth_g_force_colors = false;
    float ride_panel_alpha = 0;
    std::int32_t field_of_view_degrees = 0;
    float field_of_view_radians = 0;
    float xinput_vibration_effects_strength = 0;
    float mouse_sensitivity = 0;
    float controller_sensitivity = 0;
    float vr_comfort2 = 0;
    float vr_comfort3 = 0;
    float vr_comfort4 = 0;
    std::uint16_t picking_area = 0;
    std::int32_t undo_levels = 20;
    bool vr_comfort5 = false;
    bool vr_comfort6 = false;
    std::uint8_t vr_vignette_size = 0;
    std::uint8_t vr_comfort8 = 0;
    std::uint8_t vr_comfort7 = 0;
    bool vr_performance_hud = false;
    engine::WindowState window_state = engine::WindowState::normal;
    bool day_cycle_use_current_time = false;
    bool day_cycle_use_current_date = false;
    bool day_cycle_custom_location = false;
    bool console_opened = false;
    bool transparent_screenshots = false;
    bool ride_view_shakes = false;
    bool ride_view_springs = false;
    bool ride_view_look_ahead = false;
    bool fly_view_clip = false;
    bool auto_switch_nearest_ride = false;
    bool lens_flares = false;
    bool chromatic_aberration_effect = false;
    bool mouse_invert_y = false;
    bool quick_exit_with_escape = false;
    bool xinput_vibration_effects = false;
    bool auto_check_for_updates = false;
    bool auto_check_for_updates_has_last_time = false;
    std::uint8_t render_scale = 100;
    bool vertical_sync = false;
    bool limit_frame_rate = false;
    bool bloom_effect = false;
    bool bloom_effect_vr = false;
    bool sun_shafts = false;
    bool ssao = false;
    bool ssao_vr = false;
    bool high_lod_screenshots = false;
    bool depth_of_field = false;
    bool depth_of_field_manual_mode = false;
    bool unpersisted_after_depth_of_field_manual_mode = false;
    bool telemetry_server_enable = false;
    std::uint16_t telemetry_server_port = 0;
    MouseWheelMode mouse_wheel_mode = MouseWheelMode::zoom;
    SmoothScrolling smooth_scrolling = SmoothScrolling::medium;
    GuiTheme gui_theme = GuiTheme::automatic;
    MessageWindowPolicy errors_and_warnings = MessageWindowPolicy::all;
    engine::gui::SplitterMode splitter_mode = engine::gui::SplitterMode::single;
    bool imperial_units = false;
    std::uint8_t texture_filter = 0;
    std::uint8_t poster_multiple = 0;
    PosterQuality poster_quality = PosterQuality::off;
    WindowDisplayMode display_mode = WindowDisplayMode::window;
    AntialiasingMode fsaa = AntialiasingMode::off;
    AspectRatio aspect_mode = AspectRatio::automatic;
    std::uint8_t shadow_quality = 0;
    LevelOfDetailDistance lod_distance = LevelOfDetailDistance::very_near;
    BackgroundQuality background_quality = BackgroundQuality::low;
    TextureResolution texture_resolution = TextureResolution::very_low;
    LightShaftQuality light_shaft_quality = LightShaftQuality::low;
    bool font_smoothing_enabled = false;
    engine::RendererBackend graphics_api = engine::RendererBackend::automatic;
    std::uint8_t interface_scale = 1;

    Settings();
    void reset();
    void load(engine::JobState& job_state);
    void save(engine::JobState& job_state) const;
    void save_commands(engine::Properties& properties) const;
    void write_properties(engine::Properties& properties) const;
    void load_commands(engine::Properties const& properties);
    void enforce_g_force_limit_order();
    float mouse_sensitivity_factor() const;
    float controller_sensitivity_factor() const;
    Settings& assign(Settings const& source);
    void remove_files_to_delete();
};

Settings const* settings();

bool& borderless_instead_of_windowed();
bool& timedemo_mode();
bool developer_mode();
engine::FilePath const& application_data_path();

std::uint8_t key_code(char const* name);
MouseButton button_code(char const* name);
char const* key_name(std::uint8_t code);
char const* button_name(MouseButton button);
bool key_text(std::uint8_t code, std::string& text);
bool button_text(MouseButton button, std::string& text);
}
