#pragma once

#include "engine/file_path.hpp"
#include "engine/flags.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/partial_texture.hpp"
#include "engine/ref_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"
#include "engine/gui/window_focus_state.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace engine {
struct JobState;
struct PartialTexture;
}

namespace engine::gui {
struct View;
struct ButtonView;
struct CheckBoxView;
struct ComboBoxView;
struct SpinButtonView;
struct ButtonView;
struct ImageMapView;
struct ImageView;
struct ToolButtonView;
struct ListView;
struct TextFieldView;
struct TabView;
struct MenuBarView;
struct CanvasView;
struct ColorFieldView;
struct SliderView;
struct TreeView;
struct TableView;
struct CheckBoxView;
struct RadioButtonGroupView;
struct BorderView;
struct ScrollView;
struct LabelView;
struct SplitterView;
struct HTMLView;
struct NavigationEvent;
struct CustomTextureSet;
struct SystemCursor;
struct GuiRenderer;
struct Graphics;
struct Font;
struct Skin;
struct SkinClass;
struct SkinStyle;
enum class ResizeEdge;

void release_partial_texture_later(CountedPartialTexture& texture);
void trim_released_textures(bool release_all);
bool gui_textures_swap_red_and_blue();

enum class WindowStyle {
    titled = 1u << 0,
    resizable = 1u << 1,
    movable = 1u << 2,
    base_window = 1u << 3,
    topmost = 1u << 4,
    skinless = 1u << 5,
    centered = 1u << 6,
    modal = 1u << 7,
    always_active = 1u << 8,
    closable = 1u << 9,
    tooltip = 1u << 10,
    input_filter = 1u << 11,
    without_fading = 1u << 12,
    without_shadow = 1u << 13,
    without_alpha_channel = 1u << 14,
    translucent = 1u << 15,
    popup_menu = 1u << 16,
    menu_bar = 1u << 17,
    custom_background = 1u << 18,
    without_default_focus = 1u << 19,
    without_focus_state = 1u << 20,
    closes_without_waiting = 1u << 21,
    reachable_under_modal = 1u << 22,
    hidden_from_pointer = 1u << 23,
};

}

template <>
inline constexpr bool is_flag_enum<engine::gui::WindowStyle> = true;

namespace engine::gui {

struct Window : GUIObject {
    explicit Window(WindowStyle const* requested_style);
    ~Window() override;

    char const* skin_class_name() const override;
    void apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* skin_style) override;
    bool is_in_state(std::int32_t state) const override;
    std::int32_t integer_property(char const* name) const override;
    bool string_property(char const* name, std::string* result) override;
    Window* containing_window() const override;
    virtual bool key_down(KeyCode key, std::int32_t scan_code, KeyAction action);
    virtual bool character_typed(std::int32_t character);
    virtual bool navigate(NavigationEvent const* event);
    virtual void show();
    virtual void hide();
    virtual void draw_background(Graphics* graphics);

    struct ResizeView;
    struct CloseButtonView;
    struct MoveView;

    bool hide_requested = false;
    Rect content_rect;
    Rect rect;
    IntrusivePointer<View> root_view;
    IntrusivePointer<View> content_view;
    IntrusivePointer<View> default_button_view;
    IntrusivePointer<View> default_view_reference;
    std::array<IntrusivePointer<View>, 8> resize_views;
    IntrusivePointer<View> close_button_view;
    IntrusivePointer<View> move_view;
    IntrusivePointer<Font> font;
    IntrusivePointer<RefObject> event_callback;
    std::uint32_t background_color = 0;
    WindowStyle style{};
    float alpha = 0.0f;
    float fade = 1.0f;
    Size minimum_size;
    Insets frame_insets;
    Insets visible_insets;
    Insets title_insets;
    Insets border;
    std::int32_t shadow_size = 0;
    Point shadow_offset;
    Point drag_anchor;
    float fixed_depth = 0.0f;
    float zoom_target = 0.0f;
    float zoom_progress = 0.0f;
    double zoom = 1.0;
    std::vector<Rect> dirty_rects;
    std::vector<Rect> validated_rects;
    std::vector<IntrusivePointer<View>> animated_views;
    std::vector<IntrusivePointer<View>> updating_views;
    IntrusivePointer<CustomTextureSet> custom_texture_set;
    std::unique_ptr<WindowFocusState> focus_state;
    bool mouse_inside = false;
    bool mouse_hovered = false;
    bool fires_update_events = false;
    bool uses_fixed_depth = false;
    bool zoom_enabled = true;
    std::array<bool, 3> buttons_down{};
    bool repaint_needed = false;
    bool partial_repaint = false;
    bool active = false;
    bool shown = false;
    bool fading_in = false;
    bool fading_out = false;
    bool dragging = false;
    bool centers_on_activation = true;
    bool requests_repaint = false;
    bool content_changed = false;
    bool updating = false;
    bool resized = false;

    void unregister_window();
    void set_style(WindowStyle* requested_style);
    void update_move_view();
    void set_event_callback(RefObject* const* callback);
    void register_window();
    void set_default_button_view(View* view);
    void set_event_callback_object(RefObject* callback);
    void set_modal(bool modal);
    void set_centered(bool centered);
    void set_reachable_under_modal(bool enabled);
    void set_closes_without_waiting(bool closes_without_waiting);
    void set_input_filter(bool enabled);
    void release_view_mouse_capture();
    void set_focuses_default_view(bool focuses);
    void set_fires_update_events(bool fires);
    void set_minimum_content_size(std::int32_t width, std::int32_t height);
    void set_minimum_size(std::int32_t width, std::int32_t height);
    void set_frame(std::int32_t x, std::int32_t y, std::int32_t width, std::int32_t height);
    bool restore_rect(std::string_view uuid, bool restores_size);
    void remember_rect(std::string_view uuid) const;
    void apply_rect_change(Rect const* previous);
    void set_content_rect(Point const* position, std::int32_t width, std::int32_t height);
    void set_title(std::string const& title);
    void set_title_text(char const* title);
    void reapply_skin(Skin* applied);
    View* content_view_object();
    bool load(JobState& job, FilePath const& path, RefObject* object_callback, RefObject* window_callback);
    float opacity() const;
    void view_rect_in_window(View const* view, Rect* result) const;
    void view_to_screen(View const* view, Point const* point, Point* result) const;
    void screen_to_view(View const* view, Point const* point, Point* result) const;
    Point view_to_window(View const* view, Point point) const;
    Point window_to_view(View const* view, Point point) const;
    Vector2<double> screen_to_window(Vector2<double> const* point) const;
    IntrusivePointer<View> find_view_at(std::int32_t maximum_depth, std::int32_t* depth, View* view, std::int32_t* x, std::int32_t* y) const;
    IntrusivePointer<View> find_view_at_screen(std::int32_t maximum_depth, std::int32_t* depth, Point const* point, std::int32_t* x,
                                           std::int32_t* y) const;

    IntrusivePointer<View> find_view(char const* identifier) const;
    IntrusivePointer<GUIObject> find_object(char const* identifier) const;
    IntrusivePointer<ComboBoxView> find_combo_box_view(char const* identifier) const;
    IntrusivePointer<ButtonView> find_button_view(char const* identifier) const;
    IntrusivePointer<ImageView> find_image_view(char const* identifier) const;
    IntrusivePointer<ToolButtonView> find_tool_button_view(char const* identifier) const;
    IntrusivePointer<ImageMapView> find_image_map_view(char const* identifier) const;
    IntrusivePointer<ListView> find_list_view(char const* identifier) const;
    IntrusivePointer<TextFieldView> find_text_field_view(char const* identifier) const;
    IntrusivePointer<TabView> find_tab_view(char const* identifier) const;
    IntrusivePointer<MenuBarView> find_menu_bar_view(char const* identifier) const;
    IntrusivePointer<CanvasView> find_canvas_view(char const* identifier) const;
    IntrusivePointer<SpinButtonView> find_spin_button_view(char const* identifier) const;
    IntrusivePointer<ColorFieldView> find_color_field_view(char const* identifier) const;
    IntrusivePointer<SliderView> find_slider_view(char const* identifier) const;
    IntrusivePointer<TreeView> find_tree_view(char const* identifier) const;
    IntrusivePointer<CheckBoxView> find_check_box_view(char const* identifier) const;
    IntrusivePointer<RadioButtonGroupView> find_radio_button_group_view(char const* identifier) const;
    IntrusivePointer<BorderView> find_border_view(char const* identifier) const;
    IntrusivePointer<ScrollView> find_scroll_view(char const* identifier) const;
    IntrusivePointer<LabelView> find_label_view(char const* identifier) const;
    IntrusivePointer<SplitterView> find_splitter_view(char const* identifier) const;
    IntrusivePointer<HTMLView> find_html_view(char const* identifier) const;
    void set_view_visible(char const* name, bool visible);
    void set_view_focus(char const* name, bool focused);
    void set_view_enabled(char const* name, bool enabled);
    void set_enabled_for_all(bool enabled, std::initializer_list<char const*> names);
    void set_enabled_for_all(bool enabled, std::span<char const* const> names);
    bool is_view_enabled(char const* name) const;
    bool set_view_numeric(char const* name, double value);
    bool set_view_boolean(char const* name, bool value);
    bool set_view_integer(char const* name, std::int32_t value);
    bool set_view_string(char const* name, char const* value);
    bool set_view_text(char const* name, char const* text);
    bool set_view_text_string(char const* name, std::string const* text);
    bool set_view_color(char const* name, std::uint32_t color);
    bool set_view_tooltip(char const* name, char const* tooltip);
    bool get_view_numeric(char const* name, double* value) const;
    bool get_view_integer(char const* name, std::int32_t* value) const;
    bool get_view_boolean(char const* name, bool* value) const;
    bool get_view_float(char const* name, float* value) const;
    bool get_view_color(char const* name, std::uint32_t* color) const;
    bool get_view_string(char const* name, std::string* value) const;
    void set_view_path(char const* name, FilePath const& base, FilePath const& value, bool via_original_relative, bool allows_parent_steps);
    void get_view_path(char const* name, FilePath const& base, FilePath* value) const;
    void set_view_path_list(char const* name, FilePath const& base, std::span<FilePath const> values, bool via_original_relative,
                            bool allows_parent_steps);
    void get_view_path_list(char const* name, FilePath const& base, std::vector<FilePath>* paths) const;
    void set_view_image(JobState& job, char const* name, FilePath const& path, bool alpha_blending);
    IntrusivePointer<View> default_view();
    View* find_first_focus_view(View* root, bool requires_focusable);
    View* find_last_focus_view(View* root, bool requires_focusable);
    View* find_previous_focus_view(View* root, View* current, bool requires_focusable, bool wraps);
    View* find_next_focus_view(View* root, View* current, bool requires_focusable, bool wraps);

    void update_zoom_animation(float delta);
    bool is_animating() const;
    void set_listener(CustomTextureSet* listener);
    bool update_fade(float delta);
    void update_animated_views(std::int32_t time, float delta);
    void update(std::int32_t time, float delta);
    void add_animated_view(View* view);
    void remove_animated_view(View* view);

    void set_requests_repaint(bool attached);
    void set_visible(bool visible);
    void send_show_event();
    void send_activate_event();
    void send_hide_event();
    void send_close_event();
    void focus_default_view();
    void bring_to_front();
    void set_active(bool activated);
    void reset_mouse_state();
    bool fire_event(WindowEvent type, std::int32_t argument, Variant const& first, Variant const& second);
    bool fire_input_event(EventType type, void const* data);
    void fire_activated_event(std::int32_t argument);
    void fire_mouse_entered();
    void fire_mouse_exited();
    void dispatch_scroll(WheelMotion const* motion, Point const* point);
    bool dispatch_gesture(std::uint8_t gesture, Point const* point, float amount);
    void constrain_to_screen();
    IntrusivePointer<View> find_hover_view(Point const* point);
    bool probe_pointer_target(Point const* point, IntrusivePointer<SystemCursor>* cursor);
    void draw(GuiRenderer* gui_renderer, Graphics* graphics);
    void paint_view(Graphics* graphics, View* view, std::vector<Rect> const* rects);
    void remove_validated_rects();
    void add_validated_rect(Rect const* area);
    bool mouse_button(MouseButton button, ButtonAction button_state, Point const* point);

    void invalidate(bool partial, Rect const* area);
    void refresh_after_focus_change();
    void merge_dirty_rects();
    void mark_repaint();
    void install_frame_view(IntrusivePointer<View>& slot, View* view);
    bool split_first_validated_overlap();
    void resize_root_view(std::int32_t width, std::int32_t height);
    void send_window_event(WindowEvent type, std::int32_t argument, Variant const* value);
    void place_content_rect();
    void invalidate_whole_window();
    Point window_local_point(Point const* point) const;
    bool inside_window_rect(Point const& local) const;
    bool matches_depth(float depth) const;
    bool contains_screen_point(Point const& point) const;
    bool has_style(WindowStyle flag) const;
    bool is_open() const;
    void show_unless_open();
    void replace_view(char const* identifier, RefObject* const* view, bool keep_identifier, bool keep_event_callback, bool keep_tooltip);
    bool accepts_focus_navigation() const;
    void focus_first_view(bool by_navigation);
    void publish_rect(Rect const& previous);
    Point constrained_position(Point const& position, std::int32_t width, Size const& screen) const;

private:
    template <typename Typed, Typed* (View::*cast)()>
    IntrusivePointer<Typed> find_typed_view(char const* identifier) const;
    template <typename Operation>
    bool with_view(char const* name, Operation operation) const;
    bool activate_view(char const* identifier) const;
    bool is_zoomed() const;
    Vector2<double> unzoomed_screen_point(Point const* point) const;
    static View* create_resize_view(ResizeEdge edge, bool corner);
    static void set_frame_view_state(View* view, bool enabled);
    static bool merge_adjacent_rects(std::vector<Rect>* rects);
    static bool remove_contained_rects(std::vector<Rect>* rects);
    static bool split_overlapping_rects(std::vector<Rect>* rects);
    static void merge_dirty_rects(std::vector<Rect>* rects);
    static void place_corner_button(View& button, SkinStyle const* style, char const* rect_name, char const* origin_x_name, char const* origin_y_name);
    static void place_resize_border(View& border, std::int32_t size, Attachment const& attachment);
    static bool is_captioned_control(View* view);
    static View* captioned_control(View* container, LabelView const* label);
    static void center_on_row(LabelView* label, View const* control);
    static void center_captions_on_controls(View* container);
};

IntrusivePointer<Window> create_window(WindowStyle const* style);
IntrusivePointer<Window> load_window_file(FilePath const& path, RefObject* object_callback, RefObject* window_callback);
}
