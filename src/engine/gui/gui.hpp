#pragma once

#include "engine/gui/gui_image_batch.hpp"
#include "engine/gui/gui_batches.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_font_cache.hpp"
#include "engine/gui/gui_layout.hpp"
#include "engine/gui/gui_recent_data.hpp"
#include "engine/gui/gui_sorting.hpp"
#include "engine/gui/gui_timer_callback.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/matrix.hpp"
#include "engine/partial_texture.hpp"
#include "engine/ref_object.hpp"
#include "engine/scalar_math.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/gui/gui_batch_registry.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace engine {
struct RendererContext;
struct Timer;
}

namespace engine::gui {
struct GUIEvent;
struct WindowFocusState;
struct Graphics;
struct GuiRenderer;
struct Skin;
struct GuiParameters;
struct View;
struct Window;
struct NavigationEvent;
enum class WindowStyle;
struct WindowShadow;
struct SystemCursor;

enum class HeadMountedPointerMode {
    inactive,
    mouse,
    controller,
};

struct HeadMountedGuiState {
    std::uint32_t activity_milliseconds = 0;
    GuiLayout layout;
    GuiLayout pending_layout;
    Vector3<float> pointer_hit_point;
    Vector3<float> pointer_origin;
    bool pending_layout_valid = false;
    std::int32_t controller_first_value = 0;
    bool controller_first_flag = false;
    std::int32_t controller_second_value = 0;
    bool controller_second_flag = false;
    std::array<Matrix4x3rm<float>, 3> transforms{Matrix4x3rm<float>::identity(), Matrix4x3rm<float>::identity(), Matrix4x3rm<float>::identity()};
    Vector2<float> scroll_accumulator{};
    HeadMountedPointerMode active = HeadMountedPointerMode::inactive;
    bool primary_pressed = false;
    bool secondary_pressed = false;
};

struct GuiRenderer;

struct GuiRenderParameters {
    Rect viewport;
    GuiLayout layout;
    Matrix4x3rm<float> view_transform;
    Matrix4x3rm<float> head_transform;
    bool has_transforms = false;
    bool mirrors_head_mounted = false;
};

using WindowReference = IntrusivePointer<Window>;
using WindowList = std::vector<WindowReference>;
using ViewReference = IntrusivePointer<View>;

struct CursorImage {
    std::unique_ptr<WindowFocusState> image;
    Point hotspot;
};

enum class TooltipPhase {
    idle,
    waiting,
    due,
    shown,
};

struct TooltipState {
    TooltipPhase phase = TooltipPhase::idle;
    std::uint32_t elapsed_milliseconds = 0;
};

enum class EventType;
enum class FocusReason;

void sort_windows_by_layer();
WindowReference& assign_window_reference(WindowReference& target, WindowReference const& source);
ViewReference& assign_view_reference(ViewReference& target, ViewReference const& source);
ViewReference retained_focus_view();
View* mouse_capture_view();
ViewReference retained_mouse_capture_view();
void set_mouse_capture_view(View* view);
TooltipState& tooltip_state();
bool head_mounted_pointer(Vector3<float>* hit_point, Vector3<float>* origin);
Vector2<float>& accumulated_pointer();
inline float pointer_speed = 0.0f;
void render(RendererContext* context, GuiRenderParameters const* parameters, bool overlay);
bool intersect_gui_cylinder(float depth, float extent, Vector3<float> const* origin, Vector3<float> const* direction, Vector3<float>* hit);
Point& tooltip_position();

WindowReference* insert_window(WindowList* list, WindowReference const* position, WindowReference const& window);

GuiBatchRegistry* gui_batch_registry();
float scale_factor();
Size& screen_size_storage();
Rect& viewport_storage();
inline bool repaint_request_storage = false;
inline bool character_suppressed_storage = false;

bool is_initialized();
float scale();
void set_font_smoothing(bool enabled);
void set_skin_variant(std::string const& variant);
void set_scale(float factor);
std::int32_t integer_scale();
std::int32_t scaled(std::int32_t value);
std::int32_t unscaled(std::int32_t value);
void scale_value(std::int32_t const& value, std::int32_t& result);
void scale_in_place(float& value);
Skin* skin();
View* focus_view();
Size* screen_size();
Point gui_to_viewport(Point const& point);
void request_repaint();
void notify_repaint_listeners();
bool is_application_active();
void set_focus_view(View* view, FocusReason focus_reason);
void warp_pointer_to_focus_view();
void warp_pointer(Point const* point);
void update_mouse_cursor(View* view, Point const* screen_point);
void update_mouse_cursor_at_pointer();
std::uint32_t set_cursor_lock(SystemCursor* cursor);
std::uint32_t cursor_lock_id();
void suppress_next_character();
void update_animation_timer();
bool focus_view_can_cut();
bool focus_view_can_copy();
bool focus_view_can_paste();
bool focus_view_can_select_all();
bool is_focus_candidate(View* view, View* container);

}
