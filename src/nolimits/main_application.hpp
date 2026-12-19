#pragma once

#include "nolimits/main.hpp"
#include "engine/application_callback_handler.hpp"
#include "engine/flags.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/message_dialog_flag.hpp"
#include "nolimits/input_activity.hpp"
#include "nolimits/settings.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/mutex.hpp"
#include "engine/read_color_pixels_cache.hpp"
#include "engine/ref_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/render_frame_parameters.hpp"
#include "nolimits/wheel_material_cache.hpp"
#include "engine/sound_layer.hpp"
#include "engine/time_service.hpp"
#include "engine/video_stream.hpp"
#include "engine/renderer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace engine {
struct File;
struct JobState;
struct RendererContext;
struct SoundLayer;
}

namespace nolimits {
struct Settings;
struct CreationMeshTemplate;

struct SceneObjectCache {
    std::vector<std::shared_ptr<void>> entries;

    std::shared_ptr<CreationMeshTemplate> load_cached_model(engine::JobState* context, engine::FilePath* path, std::int32_t const* options,
                                                              engine::Vector3<float> const* scale);
};

struct ControllerVibration {
    float speed = 0;
    float vertical_force = 0;
    float lateral_force = 0;
    float longitudinal_force = 0;
    float track_acceleration = 0;
    bool active = false;
    bool on_active_section = false;

    void reset();
    void apply(bool paused) const;
};

struct MainThreadUpdateTask {
    engine::IntrusivePointer<engine::RefObject> keep_alive;
    std::function<void()> function;
};

struct MainThreadRenderTask {
    engine::IntrusivePointer<engine::RefObject> keep_alive;
    std::function<void(engine::RendererContext*)> function;
};

struct MainThreadTasks {
    std::uint64_t pending_update_tasks = 0;
    std::uint64_t pending_render_tasks = 0;
    bool accepting = true;
    std::vector<MainThreadUpdateTask> queued_update_tasks;
    std::vector<MainThreadUpdateTask> running_update_tasks;
    std::vector<MainThreadRenderTask> queued_render_tasks;
    std::vector<MainThreadRenderTask> running_render_tasks;
    engine::Mutex mutex;

    MainThreadTasks();
    void run_update_tasks();
    void run_render_tasks(engine::RendererContext* context);
    void discard_pending_tasks();
};

struct TemporalSample {
    engine::Vector2<float> offset;
    std::uint8_t identifier = 0;
};
}

namespace engine {
struct Bitmap;
}

namespace engine {
struct FrameBuffer;
}

namespace nolimits {
struct alignas(8) PosterPass {
    std::int32_t pass_x = 0;
    std::int32_t pass_y = 0;
    std::int32_t sample_index = 0;
    bool first_of_pair = false;
    bool second_of_pair = false;
    bool clears_accumulation = false;
    bool resolves_tile = false;
    bool finishes_poster = false;
};

struct PosterScreenshot {
    std::unique_ptr<float[]> accumulation_buffer;
    engine::IntrusivePointer<engine::Bitmap> poster_bitmap;
    std::unique_ptr<std::uint32_t[]> pixels;
    std::unique_ptr<std::uint32_t[]> white_background_pixels;
    std::unique_ptr<engine::ReadColorPixelsCache> pixel_reader;
    std::vector<engine::Vector2<float>> sample_offsets;
    engine::gui::Rect viewport;
    engine::gui::Size tile_size;
    engine::gui::Size poster_size;
    engine::Vector2<float> pixel_scale;
    std::int32_t current_pass = -1;
    std::int32_t multiple = 0;
    PosterQuality sample_pattern = PosterQuality::off;
    std::int32_t sample_count = 0;
    bool transparent = false;
    std::uint8_t alpha_recovery_passes = 0;
    bool swapped_channels = false;
    bool finished = false;
    bool tile_size_mismatch = false;

    PosterScreenshot() = default;
    PosterScreenshot(PosterScreenshot const&) = delete;
    PosterScreenshot& operator=(PosterScreenshot const&) = delete;
    ~PosterScreenshot();
    void initialize(engine::gui::Size const* size, std::int32_t multiple_count, PosterQuality pattern, bool recovers_alpha,
                    bool transparent_pass);
    void release_capture_buffers();
    void release_all_buffers();
    bool save(engine::FilePath const* path);
    std::int32_t next_pass_index();
    std::int32_t pass_count() const;
    PosterPass get_pass(std::int32_t index, engine::RenderFrameParameters* parameters);
    void capture_pass(engine::RendererContext* context, PosterPass const* pass, engine::FrameBuffer* frame_buffer);
    void resolve_tile(std::int32_t pass_x, std::int32_t pass_y);
};


struct SoundDeviceOptions {
    engine::SoundOpenRequestFlag flags{};

    ~SoundDeviceOptions() {}
};

std::array<TemporalSample, 2> const& two_temporal_samples();
std::array<TemporalSample, 5> const& five_temporal_samples();
inline std::uint32_t frame_start_milliseconds = 0;
bool& view_profiling_enabled();
bool dark_clear_color_requested();
Settings* mutable_settings();

InputActivity* input_activity();
bool check_for_updates(bool automatic);
void request_application_quit();

bool gui_mouse_captured();
bool gui_controller_navigation(engine::ControllerActionState* actions, std::uint32_t time, float seconds, float sensitivity);
void editor_layout_changed(Editor* editor);

void play_click_sound();
bool gui_mouse_click(std::int32_t button, std::int32_t action, engine::gui::Point const* position);

void report_missing_graphics_driver();
bool renderer_supports_antialiasing(engine::Renderer* renderer, AntialiasingMode mode, void* reason);
inline bool sound_device_overridden = false;

struct Direct3DRendererCapabilities {
    std::int32_t vertex_shader_version = 0;
    std::int32_t pixel_shader_version = 0;
    bool unsigned_byte_normalized = false;
};

Direct3DRendererCapabilities* as_direct3d_renderer(engine::Renderer* renderer);
void log_renderer_capabilities();
bool renderer_requirements_missing();
void initialize_park_session_globals();
void release_park_session_globals();
inline std::unique_ptr<SceneObjectCache> scene_object_cache_instance;
inline std::unique_ptr<ControllerVibration> controller_vibration_instance;
inline bool wind_sound_playing = false;
float occlusion_buffer_scale();
void update_telemetry_server();
void stop_telemetry_server();
void shutdown_telemetry();
void initialize_telemetry();
bool start_telemetry_server(std::uint16_t port);
void log_fatal_message(char const* text);
inline bool head_mounted_view_mirrored = false;
enum class DetectedDeviceKind {
    none,
    oculus,
    open_vr,
    open_xr,
    other,
};

enum class DeviceSelectionOption {
    automatic = 1u << 0,
    open_vr = 1u << 1,
    open_xr = 1u << 2,
    oculus_disabled = 1u << 3,
    open_vr_disabled = 1u << 4,
    open_xr_disabled = 1u << 5,
    timedemo = 1u << 6,
};
}

template <>
inline constexpr bool is_flag_enum<nolimits::DeviceSelectionOption> = true;

namespace nolimits {
DetectedDeviceKind detect_virtual_reality_device(DeviceSelectionOption const* options);
void create_virtual_reality_device(DeviceSelectionOption const* options, std::string* error);
void deinitialize_virtual_reality_device();
std::unique_ptr<engine::VirtualRealityDevice> create_oculus_device();
std::unique_ptr<engine::VirtualRealityDevice> create_open_vr_device();
std::unique_ptr<engine::VirtualRealityDevice> create_open_xr_device(char const* application_name, std::uint32_t application_version, std::uint64_t engine_version);

void poll_input_activity();

void apply_unit_system();
std::int32_t maximum_texture_filter();
bool set_gui_theme(GuiTheme theme);
bool set_gui_scale(std::uint8_t interface_scale);
bool help_window_visible();
void close_help_window();
void set_vignette(float strength, float radius);
void apply_virtual_reality_vignette();
std::array<float, 5> const& level_of_detail_distances();
std::array<std::int32_t, 3> const& texture_resolution_reductions();
std::array<std::int32_t, 3> const& texture_resolution_limits();
inline float level_of_detail_offset = 0.0f;
float& level_of_detail_distance();

std::int32_t run_application(std::vector<std::string> const* arguments);
[[noreturn]] void throw_out_of_memory();
bool& telemetry_server_enabled();
bool& telemetry_server_set();
std::uint16_t& telemetry_server_port();
bool& developer_mode_enabled();

struct TelemetryWindowMessage;

struct BaseDirectoryQuery {
    std::int32_t kind = 0;
    engine::FilePath directory;
    std::string name;
};

void gui_cut();
void gui_copy();
void gui_paste();
void gui_select_all();
void set_gui_application_active(engine::ApplicationActivation active);
void gui_cancel_active_window();
void* as_default_audio_device_changed_message(void* message);

void show_status_window();

std::int8_t gui_mouse_mode();
bool job_reported_messages(engine::JobState const& job);

void limit_frame_scalar(float value);
void render_main_menu_holder(MainMenuHolder* menu, float frame_duration, engine::StereoViewSetup const* setup);
void commit_sound_listener();
void finish_head_mounted_frame();
void mark_reflection_cube_map_outdated();
}
