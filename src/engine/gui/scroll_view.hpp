#pragma once

#include "engine/bitmap.hpp"
#include "engine/gui/gui_html_view.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>

namespace engine::gui {
struct ScrollView : View {
    struct HorzBackgroundScrollBarElement;
    struct VertBackgroundScrollBarElement;
    struct CornerScrollBarElement;
    struct HorzScrollBarElement;
    struct VertScrollBarElement;
    struct ScrollBarButtonElement;
    struct ScrollBarButtonLeftElement;
    struct ScrollBarButtonRightElement;
    struct ScrollBarButtonUpElement;
    struct ScrollBarButtonDownElement;

    static constexpr float SETTLED_SCROLL_DISTANCE = 0.25f;
    static inline float smoothing_time = 0.12f;

    static float smoothing_blend(float seconds);

    ScrollView();
    ~ScrollView() override;

    char const* skin_class_name() const override;
    void apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) override;
    bool add_child_view(IntrusivePointer<View> const* child) override;
    bool remove_child_view(View* child) override;
    void focus_lost(FocusReason reason) override;
    void focus_gained(FocusReason reason) override;
    bool accepts_focus() override;
    void size_changed(Size const* size) override;
    void update(std::int32_t time, float delta) override;
    bool mouse_moved(Point const* position) override;
    bool mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const* modifiers) override;
    bool mouse_wheel(WheelMotion const* motion) override;
    bool key_down(KeyCode key, std::int32_t scan_code, KeyAction action) override;
    bool navigate(NavigationEvent const* event) override;
    void child_preferred_size_changed(View* child) override;
    ScrollView* as_scroll_view() override;

    IntrusivePointer<HorzBackgroundScrollBarElement> horizontal_background;
    IntrusivePointer<VertBackgroundScrollBarElement> vertical_background;
    IntrusivePointer<CornerScrollBarElement> corner;
    IntrusivePointer<HorzScrollBarElement> horizontal_bar;
    IntrusivePointer<VertScrollBarElement> vertical_bar;
    IntrusivePointer<ScrollBarButtonLeftElement> left_button;
    IntrusivePointer<ScrollBarButtonRightElement> right_button;
    IntrusivePointer<ScrollBarButtonUpElement> up_button;
    IntrusivePointer<ScrollBarButtonDownElement> down_button;
    IntrusivePointer<View> content;
    Size scrollbar_size;
    std::int32_t horizontal_track = 0;
    std::int32_t vertical_track = 0;
    Size page_size;
    Size content_size;
    Point scroll_position;
    Vector2<float> scroll_target;
    Vector2<float> smoothed_scroll;
    std::int32_t horizontal_drag_offset = 0;
    std::int32_t vertical_drag_offset = 0;
    std::int32_t layout_depth = 0;
    Point last_pointer;
    float repeat_delay = 0.0f;
    Vector2<float> wheel_scale{.x = 0.25f, .y = 0.25f};
    bool page_up_pressed = false;
    bool page_down_pressed = false;
    bool page_left_pressed = false;
    bool page_right_pressed = false;
    bool always_horizontal = false;
    bool always_vertical = false;
    bool keyboard_scrolling = true;

    void layout();
    void set_always_horizontal(bool always);
    void set_always_vertical(bool always);
    void update_horizontal_bar();
    void update_vertical_bar();
    void scroll_to(Point const* target);
    Vector2<float> wheel_distance(Vector2<float> const& delta) const;
    void sync_smoothed_scroll();
    void advance_smoothed_scroll(float seconds);
    void apply_scroll_change(Point const& previous);
};
}
