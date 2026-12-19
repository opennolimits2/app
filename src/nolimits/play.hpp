#pragma once

#include "engine/application_callback_handler.hpp"
#include "nolimits/play_perspective_common_view.hpp"
#include "nolimits/external_ride_camera.hpp"
#include "nolimits/external_ride_view.hpp"
#include "nolimits/fly_by_view.hpp"
#include "nolimits/player_walk_view.hpp"
#include "nolimits/pursuit_view.hpp"
#include "nolimits/ride_view.hpp"
#include "nolimits/target_view.hpp"
#include "nolimits/play_view_controller.hpp"
#include "nolimits/play_view.hpp"
#include "nolimits/script_camera.hpp"
#include "nolimits/script_runner.hpp"
#include "engine/gui/hiding_window_pointer.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "engine/stereo_view_setup.hpp"
#include "engine/vector.hpp"
#include "nolimits/play_event.hpp"
#include "nolimits/play_views.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <typeinfo>
#include <vector>

namespace engine {
struct FrameStatistics;
struct RefObject;
struct RenderFrameParameters;
struct RendererContext;
struct TimeService;
}

namespace engine::nlvm {
struct VMState;
struct VirtualMachine;
}

namespace engine::gui {
struct AddedMenuItem;
struct LabelView;
struct Point;
struct PopUpMenu;
struct View;
struct Window;
struct GUIObject;
struct ListView;
struct ObjectEventData;
}

namespace nolimits {
struct DetectNearestCoasterRunnable;
struct ControllerMappingEntry;
struct InputActivity;
enum class ControllerAction;
struct MainCommandQueue;
struct BitmapCache;
struct MainMenuControllerInput;
struct NLCoaster;
struct Park;
struct NLTrackPos;
struct Ride;
struct NLTrain;
struct PlayActionState;
struct TelemetryStatus;
struct Play;

struct PlayCommandState {
    float value = 0;
    bool held = false;
    bool triggered = false;
};

enum class PlayCommand;

enum class PlayTurnState {
    idle,
    snap_turn,
    eased_snap_turn,
    aiming_teleport,
    teleport,
    eased_teleport,
};

enum class ActionMenuSource {
    pointer,
    command,
    controller,
};

enum class PlayCommandResult {
    ignored,
    handled,
    exiting,
};

struct PlayCommandOptions {
    bool modifier_key = false;
    bool skip_state = false;
    bool from_stick = false;
};

enum class PlayExitRequest : std::uint8_t {
    none,
    main_menu,
    editor,
};

enum class RideAction {
    next_ride = 3,
    next_train = 4,
    nearest_station = 5,
};

struct PlayTurnGesture {
    float elapsed = 0;
    float delay = 0;
    float duration = 0;
    float angle = 0;
    float start_yaw = 0;
    engine::Vector3<float> target_position;
    PlayTurnState turn_pending = PlayTurnState::idle;
    std::uint8_t stick_index = 0;
    bool finished = false;
    bool active = false;
    bool aiming = false;
    bool target_valid = false;

    bool update(float const* stick, std::uint32_t index);
    bool update_teleport(float const* stick, std::uint32_t index);
    void apply(PlayViews* views, engine::StereoViewSetup* setup);
};

void set_screen_fade_level(float level);
void set_screen_fade_enabled(bool enabled);

struct PlayEventList {
    std::vector<std::unique_ptr<std::string>> free_strings;
    std::unique_ptr<PlayEvent> current;
};

struct PlayWindowFrame {
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t width = 0;
    std::int32_t height = 0;
};

struct PlayInputEnabled {
    bool movement = false;
    bool action_menu = false;
};

enum class PlayInputScopeType {
    none,
    menu,
    settings,
};

struct PlayInputScope {
    PlayInputScope* next = nullptr;
    Play* play = nullptr;
    PlayInputScopeType type = PlayInputScopeType::none;
    engine::gui::PopUpMenu* pop_up = nullptr;
    std::int8_t saved_mouse_mode = 0;
    bool mouse_mode_replaced = false;
    PlayInputEnabled saved_input_enabled;
    bool saved_input_scope_active = false;
    bool saved_cursor_shown = false;

    PlayInputScope(Play* owner, PlayInputScopeType scope_type, engine::gui::PopUpMenu* menu, bool disables_action_menu);
    PlayInputScope(PlayInputScope const&) = delete;
    PlayInputScope& operator=(PlayInputScope const&) = delete;
    ~PlayInputScope();
};

struct Play {
    Park* park = nullptr;
    ScriptRunner script_runner;
    std::vector<engine::IntrusivePointer<engine::nlvm::VirtualMachine>> script_queue;
    std::vector<engine::IntrusivePointer<engine::nlvm::VMState>> environment_scripts;
    std::vector<std::unique_ptr<Ride>> rides;
    std::vector<engine::IntrusivePointer<NLCoaster>> coaster_update_order;
    engine::gui::HidingWindowPointer<engine::gui::Window> simulation_panel;
    engine::gui::HidingWindowPointer<engine::gui::Window> debug_panel;
    engine::gui::HidingWindowPointer<engine::gui::Window> developer_panel;
    engine::gui::HidingWindowPointer<engine::gui::Window> weather_panel;
    engine::gui::HidingWindowPointer<engine::gui::Window> ride_list_panel;
    engine::gui::HidingWindowPointer<engine::gui::Window> ride_control_panel;
    engine::gui::HidingWindowPointer<engine::gui::Window> view_panel;
    engine::gui::HidingWindowPointer<engine::gui::Window> quick_help_window;
    engine::gui::HidingWindowPointer<engine::gui::Window> controller_mapping_panel;
    engine::gui::HidingWindowPointer<engine::gui::Window> controller_mapping_overview_panel;
    engine::IntrusivePointer<BitmapCache> control_panel_bitmap_cache;
    engine::IntrusivePointer<ExternalRideCamera> nearest_script_camera;
    engine::IntrusivePointer<DetectNearestCoasterRunnable> nearest_coaster_search;
    PlayWindowFrame ride_control_frame;
    std::int32_t ride_control_tab = -1;
    float ride_switch_timer = 1.03f;
    std::int32_t current_ride_index = -1;
    std::int32_t quick_help_page = -1;
    std::uint32_t update_counter = 0;
    std::uint32_t script_camera_hint_message = 0;
    float controller_look_residual_x = 0;
    float controller_look_residual_y = 0;
    float fade_level = 0;
    float fade_velocity = 0;
    float fade_follow_gain = 0;
    float fade_acceleration_up = 30.5f;
    float fade_acceleration_down = 2.0f;
    float fade_velocity_limit = 1.0f;
    std::vector<PlayCommandState> command_states;
    std::unique_ptr<PlayTurnGesture> turn_gesture;
    bool slider_update_guard = false;
    bool depth_of_field_update_guard = false;
    bool running = false;
    bool paused = false;
    bool cursor_requested = false;
    bool cursor_shown = false;
    bool input_scope_active = false;
    bool initial_view_pending = false;
    bool saved_screen_saver_allowed = false;
    PlayExitRequest exit_request = PlayExitRequest::none;
    bool editor_available = false;
    bool head_mounted_hint_shown = false;
    bool debug_panel_labels_set = false;
    bool developer_panel_labels_set = false;
    PlayInputEnabled input_enabled;
    bool saved_application_flag = false;
    bool stick_left_active = false;
    bool stick_right_active = false;
    bool stick_forward_active = false;
    bool stick_backward_active = false;
    std::uint8_t ride_hint_countdown = 0;
    PlayEventList events;
    PlayInputScope* active_scope = nullptr;

    Ride* current_ride() const;
    bool is_current_ride_train(NLTrain const* train) const;
    PlayCommandState* command_state(std::uint32_t index) const;
    void mark_active_ride(std::int32_t selected);
    void apply_controller_motion(float seconds, PlayActionState const* actions);
    void apply_head_mounted_menu_input(MainMenuControllerInput const* input, float seconds);
    void apply_controller_actions(PlayActionState const* actions);
    void relative_mouse_move(engine::gui::Point const* motion);
    void apply_movement_axes(float const* axes);
    void mouse_move(engine::gui::Point const* position);
    void key_event(engine::KeyCode key, std::int32_t scan_code, engine::KeyAction action);
    void key_command(std::int32_t key, engine::MouseButton button, bool pressed);
    void mouse_click(engine::MouseButton button, engine::gui::ButtonAction state, engine::gui::Point const* position);
    PlayCommandResult command(PlayCommand identifier, float value, bool pressed, PlayCommandOptions const& options);
    PlayCommandResult open_action_menu(ActionMenuSource source);
    void open_virtual_reality_settings();
    void show_audio_volumes();
    void select_next_ride();
    void select_nearest_station();
    void show_quick_help_page(std::int32_t step);
    void open_help();
    void toggle_weather_panel();
    void toggle_simulation_panel();
    void toggle_debug_panel();
    void toggle_ride_list_panel();
    void toggle_ride_control_panel();
    void toggle_view_panel();
    void toggle_ride_view();
    void select_next_train();
    void select_next_car();
    void select_next_seat();
    void show_messages();
    void update_turn_gesture(float seconds);
    void update_statistics_windows(engine::FrameStatistics const* statistics, engine::TimeService const* time_service, bool first, bool second, bool third);
    void update_weather_panel();
    void update_free_view(PlayViews* views);
    void update_cursor_state();
    void apply_cursor_state();
    void switch_to_nearest_ride();
    void apply_initial_view(PlayViews* views);
    void select_ride_of_coaster(NLCoaster* coaster);
    void refresh_ride_list_window();
    void refresh_ride_control_window();
    engine::gui::Window* view_panel_window();
    engine::gui::Window* simulation_panel_window();
    engine::gui::Window* ensure_quick_help_window();
    engine::gui::Window* debug_panel_window();
    engine::gui::Window* weather_panel_window();
    engine::gui::Window* ride_list_window();
    engine::gui::Window* developer_panel_window();
    engine::gui::Window* ride_control_window();
    void build_controller_mapping_window();
    engine::gui::Window* controller_mapping_window();
    engine::gui::Window* controller_mapping_overview_window();
    void toggle_controller_mapping_window();
    bool simulation_panel_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);
    bool view_panel_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);
    bool quick_help_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);
    bool debug_panel_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);
    bool developer_panel_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);
    bool weather_panel_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);
    bool ride_list_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);
    void on_pre_paint_after_sync_compute_pre_camera(engine::RendererContext* context, engine::RenderFrameParameters* parameters);
    void enter(engine::JobState& job);
    void leave();
    bool has_open_dialog();
    bool has_modal_overlay();
    void set_application_active(engine::ApplicationActivation active);
    void update_frame();
    void update();
    void render_frame(engine::RenderFrameParameters* parameters);
    Play(Park* played_park, bool from_editor);
    Play(Play const&) = delete;
    Play& operator=(Play const&) = delete;
    ~Play();
    void update_field_of_view_label();
    std::int32_t ride_index_of_list_item(engine::gui::ListView* list_view, std::int32_t row);
    bool select_ride(std::int32_t ride_index, std::int32_t train_index, std::int32_t car_index, std::int32_t seat_index);
    void precache_control_panel_bitmaps(engine::JobState* job);
    void reset_timing();
    void set_paused(bool paused);
    void reset_ride_from_panel(NLCoaster* coaster, Ride* ride);
    void fill_telemetry_status(TelemetryStatus* status);
    void apply_movement_input(PlayActionState const* actions);
    void apply_menu_movement(MainMenuControllerInput const* input);
    void request_panel_cursor();
    void select_ride(std::int32_t index);
    void place_ride_control_window(engine::gui::Window* window);
    void apply_play_time_service() const;
    void update_frames_per_second(engine::FrameStatistics const* statistics, bool first, bool second, bool third, float frames_per_second);
    void update_debug_panel(engine::FrameStatistics const* statistics);
    void update_developer_panel(engine::FrameStatistics const* statistics);
    void update_ride_window(engine::TimeService const* time_service);
    void release_movement_inputs();
    void update_script_profiling(engine::gui::Window* window);
    NLCoaster* find_coaster(std::uint32_t index) const;
    static Play* instance();
    static std::unique_ptr<Play>& instance_owner();

private:
    static void increase_simulation_speed();
    static void decrease_simulation_speed();
    static bool window_is_visible(engine::gui::Window const* window);
    static bool is_hidden_or_fading_out(engine::gui::Window const* window);
    static std::unique_ptr<PlayEvent> new_fade_event(bool fade_in);
    static std::unique_ptr<PlayEvent> new_ride_action_event(RideAction action);
    static void enable_item(engine::gui::AddedMenuItem const& added, bool enabled);
    static void fill_controller_mapping_list(engine::gui::Window* window, char const* prefix, char const* view_name,
                                             std::vector<ControllerMappingEntry> const* entries);
    static void release_command(std::vector<PlayCommandState>& states, PlayCommand command);
    static void mark_command_edge(std::vector<PlayCommandState>& states, PlayCommand command);
    static void hold_command(std::vector<PlayCommandState>& states, PlayCommand command, float value, bool held, bool edge);
    static std::string thousands_text(std::int64_t value);
    static void describe_label(engine::gui::LabelView& label, char const* text, char const* tooltip_text);
    static void set_g_force_field(engine::gui::View* field, double value, std::uint32_t color);
    static void set_g_force_field_unavailable(engine::gui::View* field);
    static void initialize_debug_panel(engine::gui::Window* window);
    static void initialize_developer_panel(engine::gui::Window* window);
    static void update_speed_field(engine::gui::Window* window, Ride* ride);
    static void disable_text_field_focus(engine::gui::Window* window, char const* identifier);
    static bool is_modifier_key(std::int32_t key);
    static SettingsCommand const* command_for_key(std::int32_t key, MouseButton button);
    static SettingsCommand const* command_for_button(MouseButton button);
    static void post_head_mounted_display_message();
};

void cycle_view_mode();
void trigger_pointed_object_action();
inline std::int32_t pointed_trigger_count = 0;

engine::IntrusivePointer<engine::RefObject> find_nearest_script_camera(engine::Vector3<float> const* position);
ActionGlyph action_glyph(InputActivity* activity, ControllerAction action, bool dark);
enum class ControllerButton {
    none,
    select_back,
    a,
    b,
    x,
    y,
    left_bumper,
    right_bumper,
    start,
    dpad_left,
    dpad_right,
    dpad_down,
    dpad_up,
    left_stick_click,
    right_stick_click,
    left_stick,
    right_stick,
};

ActionGlyph controller_action_glyph(void const* unused_owner, ControllerButton button, bool dark);

void eye_position_from_ground(engine::Vector3<float>& eye, bool custom_eye_height, float eye_height, engine::Vector3<float> const& ground);

void eye_position_from_body(engine::Vector3<float>& eye, bool custom_eye_height, float eye_height, engine::Vector3<float> const& body);

float& screen_fade_level();

bool& screen_fade_enabled();

}
