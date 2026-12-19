#pragma once

#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/key_code.hpp"
#include "engine/mouse_button.hpp"

#include <cstdint>

namespace engine {
struct LightRenderLists;
struct MainView;
struct RefObject;
struct RendererContext;
struct StereoViewSetup;
struct ViewState;

enum class ApplicationActivation : std::uint8_t {
    deactivated = 0,
    activated = 1,
    miniaturized = 2,
};

enum class RendererMessage : std::int32_t {
    close_request = 0,
    open_file = 1,
    can_cut = 2,
    cut = 3,
    can_copy = 4,
    copy = 5,
    can_paste = 6,
    paste = 7,
    can_select_all = 8,
    select_all = 9,
    activation = 10,
    cancel_active_window = 11,
    commit_editor_changes = 12,
    redraw_request = 13,
    custom_window_message = 14,
    base_directory_query = 15,
    text_input_plain = 16,
    text_input_multiline = 17,
    text_input_numeric = 18,
    display_changed = 19,
    system_theme_changed = 20,
};

struct ApplicationCallbackHandler {
    virtual ~ApplicationCallbackHandler() = default;
    virtual void update();
    virtual void render(RendererContext* context);
    virtual void finish_frame();
    virtual void on_key(KeyCode key, std::int32_t scan_code, KeyAction action);
    virtual void on_character(std::uint32_t character);
    virtual void on_resize(std::int32_t width, std::int32_t height, std::int32_t resize_type);
    virtual void on_mouse_click(MouseButton button, gui::ButtonAction action, gui::Point const* position);
    virtual void on_mouse_move(gui::Point const* position);
    virtual void on_relative_mouse_move(gui::Point const* motion);
    virtual void on_mouse_wheel(gui::WheelMotion const* motion, gui::Point const* position);
    virtual void on_renderer_ready();
    virtual void on_renderer_pre_destroy();
    virtual bool on_message(RendererMessage message, void* data);
    virtual void on_gesture(std::int32_t type, gui::GestureMotion const* motion);
    virtual void on_activated();
    virtual void prepare_render_view(RendererContext* context, ViewState* view, MainView const* target) const;
    virtual void start_occlusion_views(RendererContext* context, ViewState* view_state, MainView const* target, bool primary);
    virtual void finish_occlusion_views();
    virtual std::int64_t filter_message(std::int64_t message) const;
    virtual void on_scene_event(RendererContext* context, ViewState const* view_state);
    virtual void render_eye_view(RendererContext* context, ViewState* view_state, StereoViewSetup const* setup, MainView* view,
                                 LightRenderLists* lights, bool first_eye, bool final_pass);
};
}
