#pragma once

#include "engine/gui/gui.hpp"
#include "engine/gui/gui_batch_registry.hpp"
#include "engine/gui/gui_batches.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_font_cache.hpp"
#include "engine/gui/gui_recent_data.hpp"
#include "engine/gui/gui_sorting.hpp"
#include "engine/gui/gui_timer_callback.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/gui/ral_color_table.hpp"
#include "engine/gui/window_list_snapshot.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/partial_texture.hpp"
#include "engine/ref_object.hpp"
#include "engine/scalar_math.hpp"
#include "engine/gui/gui_layout.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace engine {
struct Timer;
}

namespace engine::gui {
struct Graphics;
struct Skin;
struct GuiParameters;
struct NavigationEvent;
struct WindowShadow;
struct SystemCursor;

struct GuiState {
    WindowList windows;
    std::vector<std::unique_ptr<WindowList>> window_list_pool;
    std::vector<Window*> registered_windows;
    std::array<WindowReference, 4> captured_windows;
    WindowReference tooltip_window;
    ViewReference tooltip_view;
    ViewReference mouse_over_view;
    ViewReference focus_view;
    ViewReference mouse_capture_view;
    std::vector<CountedPartialTexture> released_textures;
    IntrusivePointer<SystemCursor> locked_cursor;
    std::array<IntrusivePointer<SystemCursor>, 11> system_cursors{};
    std::unique_ptr<Graphics> graphics;
    std::unique_ptr<GuiRenderer> renderer;
    std::unique_ptr<Skin> skin;
    std::array<CursorImage, 7> cursor_images{};
    std::vector<std::unique_ptr<WindowShadow>> window_shadows;
    std::unique_ptr<GuiBatchRegistry> batch_registry;
    FontCache font_cache;
    std::vector<WindowDrawItem> draw_items;
    std::vector<IntrusivePointer<GuiTimerCallback>> animation_clients;
    std::vector<std::function<void()>> deferred_calls;
    std::vector<IntrusivePointer<RefObject>> repaint_listeners;
    std::unique_ptr<Timer> timer;
    std::unique_ptr<HeadMountedGuiState> head_mounted;
    GuiLayout layout;
    RecentData recent_data{.colors = {0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu,
                                      0xffffffffu, 0xffffffffu, 0xffffffffu}};
    std::unique_ptr<RalColorTable> ral_colors;

    bool send_event(GUIEvent const& event);
    bool process_event(GUIEvent const& event);
    void render(RendererContext* context, GuiRenderParameters const* parameters, bool overlay);
    void draw_cursor(GuiRenderer* gui_renderer, CursorShape shape, Vector2<float> const* position, float depth);
    void apply_layout(GuiLayout const* new_layout);
    GuiState();
    GuiState(GuiState const&) = delete;
    GuiState& operator=(GuiState const&) = delete;
    ~GuiState();
    bool load_skin(GuiParameters const* parameters);
    void process_activate_window(GUIEvent const& event);
    void process_show_window(GUIEvent const& event);
    void process_hide_window(GUIEvent const& event);
    void process_close_window(GUIEvent const& event);
    void process_release_mouse_capture();
    void process_mouse_move(GUIEvent const& event);
    bool process_mouse_button(GUIEvent const& event);
    void process_timer(GUIEvent const& event);
    void draw_windows(GuiRenderer* gui_renderer, Graphics* canvas, GuiRenderParameters const* parameters);
    static GuiState*& instance();
    static std::unique_ptr<GuiState>& owned_instance();
    WindowListSnapshot window_list_snapshot();
    bool move_first_matching_window(std::size_t start, std::int32_t count, bool (*matches)(WindowStyle style));
    void release_captured_window(Window* window);
    bool hover_window(Window* window, Point const& point);
    bool press_window_at(WindowReference& target, PointerInput const& input, MouseButton button, float depth);
    bool release_window_at(WindowReference& target, PointerInput const& input, MouseButton button, float depth);
    void update_animated_windows(std::int32_t now, std::int32_t last, bool any_animating);
    void show_tooltip();
    void update_tooltip(std::int32_t now, std::int32_t last);
    bool move_focus_by_navigation(void (GuiState::*move)(Window*, bool));
    void focus_next_view(Window* window, bool by_navigation);
    void focus_previous_view(Window* window, bool by_navigation);
    void set_mouse_over_view(View* view, Point const* screen_point);
    bool has_dialog_window() const;
    void dispatch_window_state_event(EventType type, Window* window);
    void add_cursor_item(float x, float y, float depth);
    void draw_window_item(GuiRenderer* gui_renderer, Graphics* canvas, Window* window);
    IntrusivePointer<Font> load_cached_font(FilePath const& path, std::int32_t pixel_size, bool antialiasing, bool no_lcd_smooth);
    CountedPartialTexture acquire_partial_texture(std::uint32_t const* pixels, std::int32_t stride, std::int32_t width, std::int32_t height,
                                                  std::uint8_t filter, TextureFlag* flags);
    template <bool (View::*query)() const>
    bool focus_view_query() const;
    bool send_navigation_event(NavigationEvent* navigation);
    bool pointer_hit_for_screen(std::int32_t x, std::int32_t y, GuiLayout* hit);
    bool send_pointer_button_event(MouseButton button, ButtonAction button_state, GuiLayout const* hit);
    bool send_scroll_event(WheelMotion const* motion, GuiLayout const* hit);
    bool send_mouse_wheel_event(WheelMotion const* motion, Point const* position);
    bool send_gesture_event(std::int32_t type, GestureMotion const* motion);

private:
    void hide_tooltip();
};
}
