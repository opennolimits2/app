#pragma once

#include "engine/application_callback_handler.hpp"
#include "engine/owned_entity_extra_data_slot.hpp"
#include "engine/file_path.hpp"
#include "engine/flags.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_timer_callback.hpp"
#include "engine/gui/gui_layout.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "nolimits/library_versions.hpp"
#include "engine/main_view.hpp"
#include "engine/read_color_pixels_cache.hpp"
#include "engine/frame_buffer.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/poisson_disc_sampler.hpp"
#include "engine/ref_object.hpp"
#include "engine/render_frame_parameters.hpp"
#include "engine/coverage_buffer_helper.hpp"
#include "engine/hdr_helper.hpp"
#include "nolimits/occlusion_query_pool.hpp"
#include "nolimits/particle_lighting.hpp"
#include "nolimits/point_light_volume.hpp"
#include "nolimits/projected_decal.hpp"
#include "nolimits/renderer_objects.hpp"
#include "nolimits/startup_parameters.hpp"
#include "engine/renderer.hpp"
#include "engine/time_service.hpp"
#include "nolimits/time_statistics.hpp"
#include "engine/vector.hpp"
#include "engine/view_state.hpp"
#include "engine/virtual_reality_device.hpp"
#include "nolimits/main_window.hpp"
#include "nolimits/menu_background.hpp"
#include "nolimits/software_occlusion_buffer_state.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace engine {
struct CoverageBufferHelper;
struct GameObject;
struct HDRHelper;
struct VirtualRealityDevice;
struct LightRenderLists;
struct ReflectionCubeMapHelper;
struct RendererContext;
struct Shader;
struct ShaderSource;
struct SoftwareOcclusionState;
struct StereoParameters;
struct StereoViewSetup;
struct SoundPlayHandle;
}

namespace nolimits {
enum class OcclusionCullingMode;
struct Editor;
struct Play;
struct RCSoundLayer;
struct MainMenuHolder;
struct MainMenuControllerInput;
struct ParkLoadedListener;
struct PlayViews;
struct MainCommandQueue;

enum class RenderTarget {
    main_view,
    screenshot,
    transparent_screenshot,
    cube_map_screenshot,
    poster_tile,
    video_frame,
    video_cube_face,
};

enum class PointerSource {
    none,
    head_direction,
    mouse,
};

struct Terrain;

struct RenderWaterFlags {
    bool terrain_water_visible = false;
    bool water_surface_visible = false;
    bool camera_under_water = false;
};

struct GlobalMaterialShaders {
    std::shared_ptr<engine::Shader> test_texture_shader;
    std::shared_ptr<engine::Shader> copy_depth_shader;
    std::shared_ptr<engine::Shader> clear_forward_alpha_shader;
};

struct MainContext {
    std::array<PointLightVolume, 3> point_light_outside_volumes{};
    std::array<PointLightVolume, 3> point_light_inside_volumes{};
    std::array<PointLightVolume, 3> spot_light_outside_volumes{};
    std::array<PointLightVolume, 3> spot_light_inside_volumes{};
    std::array<PointLightVolume, 3> spot_light_cookie_outside_volumes{};
    std::array<PointLightVolume, 3> spot_light_cookie_inside_volumes{};
    std::array<PointLightVolume, 3> spot_light_shadow_outside_volumes{};
    std::array<PointLightVolume, 3> spot_light_shadow_inside_volumes{};
    std::array<PointLightVolume, 3> spot_light_shadow_cookie_outside_volumes{};
    std::array<PointLightVolume, 3> spot_light_shadow_cookie_inside_volumes{};
    std::array<std::array<PointLightVolume, 2>, 3> projected_decal_volumes{};
    OcclusionQueryPool occlusion_queries{};
    std::unique_ptr<ParkLoadedListener> park_loaded_listener;
    GlobalMaterialShaders global_material_shaders{};

    MainContext() = default;
    MainContext(MainContext const&) = delete;
    MainContext& operator=(MainContext const&) = delete;
    ~MainContext();
    void create_global_materials(engine::JobState& job);
    void release_global_material_shaders();
    void update_light_shafts(bool full, bool multisampling);
    void render_light_volumes(engine::RendererContext* renderer_context, engine::MainView* view, engine::gui::Rect const* viewport);
    void render_projected_decals(engine::RendererContext* renderer_context, engine::ViewState const* view_state, engine::MainView const* view,
                                 std::vector<ProjectedDecalInstance>& decals, bool final_pass);
    void clear_spot_volume_helper();
    void create_spot_volume_helper(engine::JobState& job);
};

struct TimedemoStatistics {
    std::uint32_t start_milliseconds = 0;
    std::uint32_t frame_count = 0;
    std::uint64_t start_nanoseconds = 0;
    std::vector<std::uint32_t> frame_microseconds;
};

struct VideoExportInterface;

struct VideoExportFrame {
    void* pixels = nullptr;
    std::int16_t* samples = nullptr;
    std::int32_t sample_count = 0;
};

enum class FrameFormat {
    bitmap_rows,
    jpeg,
    rgb24,
    png,
    yuv422,
};

struct VideoExport {
    std::unique_ptr<VideoExportInterface> encoder;
    std::shared_ptr<engine::Texture> render_texture;
    std::shared_ptr<engine::Texture> cube_render_texture;
    engine::IntrusivePointer<engine::FrameBuffer> render_frame_buffer;
    std::shared_ptr<engine::Shader> accumulate_shader;
    std::unique_ptr<engine::ReadColorPixelsCache> pixel_reader;
    std::shared_ptr<engine::Shader> conversion_shader;
    engine::IntrusivePointer<engine::FrameBuffer> preview_frame_buffer;
    std::int32_t previous_mouse_mode = 0;
    std::int32_t blur_sample_count = 0;
    std::int32_t frame_phase = 0;
    std::int32_t frame_cycle_length = 0;
    engine::gui::Size export_size;
    engine::gui::Size size;
    engine::gui::Size previous_size;
    std::int32_t frame_count = 0;
    std::int32_t motion_blur_samples = 0;
    std::int32_t skipped_start_frames = 0;
    bool shows_preview = false;
    bool frame_ready = false;
    bool swapped_channels = false;
    bool sun_shafts_overridden = false;
    bool occlusion_culling_overridden = false;
    OcclusionCullingMode previous_occlusion_culling = OcclusionCullingMode{};
    bool vertical_sync_was_enabled = false;
    float pending_audio_samples = 0.0f;

    VideoExport() = default;
    VideoExport(VideoExport const&) = delete;
    VideoExport& operator=(VideoExport const&) = delete;
    ~VideoExport();

    void discard_frame_audio();
};

struct Main;
struct MainButton;
struct MainMenuHolder;
struct SoundDeviceOptions;
struct SavedProjection;
struct WindowRequest;
struct LoopResult;
struct ToneMappingVariant;

struct MainThreadTasks;
struct CausticsManager;
struct LoadingPreviewCustomTextureSet;
struct PosterScreenshot;
struct TelemetryWindowMessage;

enum class ApplicationState {
    idle,
    menu,
    editor,
    loading,
    entering_play,
    play,
    dialog,
    video_intro,
    video_intro_finished,
};

enum class ScreenshotRequest {
    none,
    screenshot,
    poster,
    cube_map,
};

enum class LitPassFlag {
    sun_shadows = 1u << 0,
    ambient_occlusion = 1u << 1,
    underwater = 1u << 2,
    final_pass = 1u << 3,
};
}

template <>
inline constexpr bool is_flag_enum<nolimits::LitPassFlag> = true;

namespace nolimits {

enum class RecenterHintPhase {
    not_requested,
    requested,
    delayed,
    due,
    shown,
};

struct Main : engine::ApplicationCallbackHandler {
    Main();
    ~Main() override;

    std::unique_ptr<MainContext> context;
    engine::IntrusivePointer<MainWindow> main_window;
    engine::IntrusivePointer<engine::gui::Window> info_window;
    engine::IntrusivePointer<engine::gui::Window> loading_view;
    engine::IntrusivePointer<MenuBackground> menu_background;
    engine::IntrusivePointer<engine::gui::GuiTimerCallback> update_timer;
    std::vector<std::uint64_t> display_mode_indices;
    std::vector<engine::gui::Size> window_sizes;
    RendererObjects renderer_objects;
    std::unique_ptr<engine::MainView> main_view;
    std::unique_ptr<engine::MainView> alternate_view;
    std::unique_ptr<engine::HDRHelper> hdr_helper;
    engine::IntrusivePointer<CausticsManager> caustics_manager;
    std::unique_ptr<ParticleLighting> particle_lighting;
    std::shared_ptr<engine::Texture> shadow_rotation_disc_texture;
    std::unique_ptr<MainMenuHolder> head_mounted_main_menu;
    std::unique_ptr<PosterScreenshot> poster_screenshot;
    std::unique_ptr<VideoExport> video_export;
    bool taking_screenshot = false;
    std::array<SoftwareOcclusionBufferState, 2> occlusion_buffers{};
    std::vector<ProjectedDecalInstance> projected_decals;
    bool collects_projected_decals = false;
    ScreenshotRequest screenshot_request = ScreenshotRequest::none;
    engine::RendererBackend renderer_type = engine::RendererBackend::automatic;
    VirtualRealityMode virtual_reality_mode = VirtualRealityMode::automatic;
    RecenterHintPhase recenter_hint_phase = RecenterHintPhase::not_requested;
    bool redraw_requested = false;
    bool play_redraw_requested = false;
    bool play_from_editor = false;
    bool sun_shadows_enabled = false;
    bool sun_shadows_allowed = false;
    bool sun_shadows_active = false;
    bool reflection_capture_active = false;
    bool loading_image_missing = false;
    bool loading_image_fills_screen = false;
    bool render_targets_recreate_requested = false;
    bool renderer_objects_created = false;
    bool main_loop_ready = false;
    std::array<bool, 3> antialiasing_modes_supported{};
    bool multisampling_supported = false;
    bool scene_resolve_pending = false;
    bool head_mounted_display_present = false;
    std::uint8_t temporal_sample_counter = 0;
    std::uint32_t last_mouse_move_milliseconds = 0;
    engine::IntrusivePointer<LoadingPreviewCustomTextureSet> loading_preview_textures;
    engine::RenderFrameParameters render_frame_parameters;
    std::unique_ptr<TimedemoStatistics> timedemo_statistics;
    std::unique_ptr<MainThreadTasks> main_thread_tasks;
    std::optional<std::vector<std::string>> restart_arguments;

    void open_park(engine::FilePath const& path, bool paused);
    void reenter_play(bool paused);
    void close_park();
    void refresh_reflections();
    void finish_frame() override;

    void leave_play();
    void show_main_menu();
    void start_play(engine::FilePath const* path, bool paused);
    void show_starting_up(engine::JobState& job);
    void enter_play(engine::JobState& job, bool paused);

    void on_key(engine::KeyCode key, std::int32_t scan_code, engine::KeyAction action) override;
    void on_character(std::uint32_t character) override;
    void on_mouse_move(engine::gui::Point const* position) override;
    void on_relative_mouse_move(engine::gui::Point const* motion) override;
    void on_mouse_wheel(engine::gui::WheelMotion const* motion, engine::gui::Point const* position) override;
    void on_gesture(std::int32_t type, engine::gui::GestureMotion const* motion) override;
    std::int64_t filter_message(std::int64_t message) const override;
    void on_scene_event(engine::RendererContext* context, engine::ViewState const* view_state) override;
    bool has_loading_preview() const;
    void request_screenshot();
    void request_poster_screenshot();
    void toggle_video_export();
    void start_poster_screenshot();
    void on_scene_object_instance_added(engine::JobState* job) const;
    void notify_park_loaded(engine::JobState& job, Park* park);

    void handle_shortcut_key(std::int32_t key, bool pressed);
    void stop_video_recording();
    bool start_video_recording();
    engine::gui::Window* main_gui();
    void show_menu_background();
    void compute_gui_layout(engine::gui::GuiLayout* layout, engine::gui::Rect* viewport) const;
    void prepare_render_view(engine::RendererContext* context, engine::ViewState* view, engine::MainView const* target) const override;
    void start_occlusion_views(engine::RendererContext* context, engine::ViewState* view_state, engine::MainView const* target, bool primary) override;
    void render_eye_view(engine::RendererContext* context, engine::ViewState* view_state, engine::StereoViewSetup const* setup, engine::MainView* view,
                         engine::LightRenderLists* lights, bool first_eye, bool final_pass) override;
    void log_welcome() const;
    void open_help();
    void browse_parks();
    void reset_head_mounted_view();
    void show_setup();
    void enter_editor();
    void enter_edit();

    void update() override;
    void apply_temporal_sample_offset(engine::RenderFrameParameters* parameters);
    void record_timedemo_frame();
    engine::gui::Window* obtain_loading_view();
    void finish_occlusion_views() override;
    void on_resize(std::int32_t width, std::int32_t height, std::int32_t resize_type) override;
    void on_mouse_click(engine::MouseButton button, engine::gui::ButtonAction action, engine::gui::Point const* position) override;
    void on_activated() override;
    void release_loading_view();
    void hide_menu_background();
    void release_info_window();
    void release_main_window();
    void deactivate_head_mounted_display();
    void activate_head_mounted_display();
    bool apply_head_mounted_display_state(bool active);
    bool close_park_with_query(bool forced);
    bool close_park_from_menu();
    void show_info_window();
    void hide_main_menu();
    void close_window(bool store_settings, bool keep_window_placement);
    void leave_edit();
    void on_renderer_ready() override;
    void run();
    void collect_display_modes();
    void create_renderer_objects();
    void on_renderer_pre_destroy() override;
    void apply_settings();
    static void apply_sound_settings();
    void apply_interface_scale();
    engine::Vector3<float> park_camera_ceiling(Park const* park) const;
    void on_timer(std::uint32_t time);
    void show_recenter_hint();
    void initialize_occlusion_buffers();
    void detect_virtual_reality(std::uint16_t* options, engine::Renderer* renderer);
    bool on_message(engine::RendererMessage message, void* data) override;
    void handle_telemetry_message(TelemetryWindowMessage* message);
    void render(engine::RendererContext* context) override;
    void render_loading_screen(Park* park);
    void prepare_loading_screen(engine::JobState* job, engine::FilePath const* image, bool* fills_screen);
    void take_screenshot(engine::RendererContext* context, engine::gui::Size const* size, engine::gui::Size const* render_size);
    void render_poster_tile(engine::RendererContext* context, PosterScreenshot* poster);
    void take_cube_map_screenshot(engine::RendererContext* context, void const* size, void const* render_size, bool interactive);
    void update_reflection_cube_map(engine::RendererContext* context, Park* park, engine::ReflectionCubeMapHelper* helper);
    void render_reflection_cube_face(engine::RendererContext* context, std::int32_t face, engine::ReflectionCubeMapHelper* helper);
    void render_video_frame(engine::RendererContext* context, engine::gui::Size const* render_size);
    void render_scene(engine::RendererContext* context, engine::RenderFrameParameters* parameters, bool play_prepared, bool reset_exposure,
                      RenderTarget target);
    void resolve_scene_to_postfx(engine::RendererContext* context, engine::MainView* view, engine::ViewState* view_state) const;
    void resolve_multisampled_scene(engine::RendererContext* context, engine::MainView* view, engine::ViewState* view_state);
    void resolve_temporal_antialiasing(engine::RendererContext* context, engine::MainView* view, engine::ViewState* view_state, bool subpixel_morphological,
                                       std::uint8_t const* setup_flag);
    void render_park_scene(engine::RendererContext* context, Park* park, engine::MainView* view, engine::ViewState* view_state,
                           engine::LightRenderLists* lights, LitPassFlag const* pass_flags);
    void detect_multisample_edges(engine::RendererContext* context, engine::MainView* view, engine::gui::Rect const* viewport);
    void render_lit_scene(engine::RendererContext* context, Park* park, std::int32_t sample_variant, engine::MainView* view, engine::ViewState* view_state,
                          engine::LightRenderLists* lights, LitPassFlag const* pass_flags);
    void render_scene_overlays(engine::RendererContext* context, engine::ViewState* view_state, engine::StereoViewSetup const* setup);
    void render_occluder_overlay(engine::RendererContext* context, engine::ViewState* view_state);
    void render_sun_effects(engine::RendererContext* context, Park* park, engine::ViewState* view_state);
    void release_loading_preview();
    void apply_current_gui_layout();
    void layout_main_windows();
    void release_light_shaders(std::size_t index);
    void add_projected_decal(ProjectedDecal const& decal, engine::Matrix4x3rm<float> const& world);
    void build_loading_images(engine::Bitmap* bitmap, bool park_image);
    void copy_linear_depth(engine::RendererContext* context, engine::MainView* view, engine::ViewState* view_state, bool partial_viewport,
                           engine::ViewPassType pass_type) const;
    void render_gui_layer(engine::RendererContext* context, engine::StereoViewSetup const* setup, bool first_eye, bool overlay) const;
    void prepare_application();
    std::int32_t run_renderer();
    bool start_video_export(engine::JobState& job);
    void present_video_preview(engine::RendererContext* context);
    void convert_cube_frame(engine::RendererContext* context);
    void accumulate_motion_blur_frame(engine::RendererContext* context);
    void convert_motion_blur_frame(engine::RendererContext* context);
    void render_editor_frame(engine::RendererContext* context, engine::MainView& view, engine::RenderFrameParameters* parameters) const;
    void render_play_frame(engine::RendererContext* context, engine::MainView& view, engine::RenderFrameParameters* parameters, bool play_prepared,
                           RenderTarget target) const;
    void apply_shadow_settings(bool head_mounted);
    void create_sun_ignore_shadows_shaders(engine::JobState& job, engine::ShaderSource const& source, std::int32_t mode_count, bool flipped);
    void create_sun_without_shadows_shaders(engine::JobState& job, engine::ShaderSource const& source, std::int32_t mode_count, bool flipped);
    void create_sun_with_shadows_shaders(engine::JobState& job, engine::ShaderSource const& source, std::int32_t mode_count, bool flipped);
    void create_tone_mapping_shaders(engine::JobState& job);
    void create_sample_count_shaders(engine::JobState& job);
    void build_point_light_volumes(std::size_t mode);
    void recreate_caustics_manager(engine::JobState& job);
    void recreate_particle_lighting();
    void recreate_spot_volume_helper(engine::JobState& job);
    float scene_render_scale() const;
    bool gui_drawn_after_present() const;
    engine::gui::Size render_target_size() const;
    void resize_render_targets();
    bool start_renderer();
    WindowRequest window_request();
    LoopResult run_windows();
    void render_flat_gui(engine::RendererContext* context) const;
    bool antialiasing_supported() const;
    std::optional<ToneMappingVariant> tone_mapping_variant(std::int32_t mode) const;
    std::optional<char const*> sample_count_define(std::int32_t mode) const;
    bool enter_reflection_cube_map_render(Park* park, engine::RendererContext& context, engine::ReflectionCubeMapHelper& helper, std::int32_t const& face);
    static Main* instance();
    static std::unique_ptr<Main>& instance_owner();

private:
    static SoundDeviceOptions sound_device_options();
    static void log_directory(char const* format, engine::FilePath const& directory, std::string& text);
    static engine::IntrusivePointer<MainButton> create_button(engine::JobState& job, char const* normal, char const* hover, char const* pressed, bool transparent);
    static void insert_button(engine::gui::Window* window, char const* identifier, engine::IntrusivePointer<MainButton> const button);
    static bool multisampled(engine::MainView const* view);
    static void restore_projection(engine::ViewState* view_state, SavedProjection const& saved);
    static void render_terrain_pass(engine::RendererContext* context, Park* park, engine::ViewState* view_state, bool depth_pass, engine::MainView* view);
    static float sampled_visibility(engine::LightEntity const* light, engine::ViewState const* view_state, engine::Vector3<float> const& position,
                                    engine::Vector2<float> const& moved_xy, float moved_z, engine::Vector3<float> const& up, engine::Vector3<float> const& right);
    static engine::IntrusivePointer<engine::FrameBuffer> build_single_texture_frame_buffer(engine::FrameBufferUsage usage,
                                                                                                std::shared_ptr<engine::Texture> const& texture);
    static bool create_conversion_shader(std::shared_ptr<engine::Shader>& target, engine::JobState& job, char const* shader_path);
    static void draw_cube_conversion_quad(engine::DynamicDraw* draw, engine::Vector4<float> const& corners, float lower_v, float upper_v, bool clockwise);
    static void render_menu_overlay(engine::StereoViewSetup* setup, engine::ViewState* view_state, MainMenuHolder* menu);
    template <typename Configure>
    static void create_sun_shader(std::shared_ptr<engine::Shader>& target, engine::JobState& job, engine::ShaderSource const& source, Configure const& configure);
    static void create_motion_vector_shader(std::shared_ptr<engine::Shader>& target, engine::JobState& job, char const* message, char const* shader_path);
    static void render_background_scene_objects(engine::RendererContext* context, engine::ViewState* view_state, Park* park, bool primary_pass, bool depth_only);
    static std::unique_ptr<VideoExportInterface> create_video_export_encoder_standard(FrameFormat type, float jpeg_quality);
    static std::unique_ptr<VideoExportInterface> create_video_export_encoder_alternate(FrameFormat type, float jpeg_quality);
    static double frames_per_second(std::uint32_t frame_microseconds);
    static void render_cloud_object(engine::RendererContext* context, engine::ViewState* view_state, engine::GameObject* object);
    static engine::Plane<float> horizontal_plane(float offset);
    static std::int32_t clamp_export_dimension(std::int32_t value, std::int32_t maximum);

    static engine::Vector3<float> view_direction(double yaw, double pitch);
    static engine::gui::Size window_render_size(float scale);
    static bool play_is_running();
    static std::uint16_t post_effect_flags(std::uint32_t render_flags, bool head_mounted);
    static void place_at_head_mounted_depth(engine::gui::Window& window);
    static void initialize_user_interface(engine::gui::Rect const* viewport, engine::gui::GuiLayout const* layout);
    static bool font_smoothing_active(engine::Renderer* renderer, bool enabled, engine::gui::GuiLayout const* layout);
    static void set_font_smoothing(bool enabled);
};

ApplicationState& application_state();
bool load_park(engine::JobState& job, engine::FilePath const& path);
bool& attraction_mode();
inline bool sound_frame_pending = false;
void finish_sound_frame();
void set_renderer_title_suffix(engine::Renderer* renderer, char const* suffix);

bool& stereo_mode();
inline bool gui_layout_pending = false;
bool frame_latency_control_available();

bool gui_key_event(engine::KeyCode key, std::int32_t scan_code, engine::KeyAction action);
bool gui_character_event(std::uint32_t character);
void gui_mouse_move_event(engine::gui::Point const* position);
std::int8_t set_gui_mouse_mode(std::uint8_t mode);

void editor_relative_mouse_move(Editor* editor, engine::gui::Point const* motion);

void flush_main_command_queue(MainCommandQueue* queue);
bool main_menu_holder_active(MainMenuHolder const* menu);
MainMenuControllerInput const* main_menu_holder_controller_input(MainMenuHolder const* menu);
bool status_window_visible();
void hide_status_window();
void flush_pending_scene_objects(engine::RendererContext* context);
bool view_profiling_active();
RenderWaterFlags& render_water_flags();
bool faulty_omp_library();

engine::gui::Window* status_window();
engine::IntrusivePointer<engine::gui::Window>& status_window_owner();

PlayViews* play_views_instance();

bool& head_mounted_mode();

}
