#pragma once

#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/key_code.hpp"
#include "engine/mouse_button.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace engine::gui {
struct Window;
struct Graphics;
struct GuiRenderer;
struct GUIRectElementObject;
struct ViewIteratorCallback;
struct GUIObjectIteratorCallback;
struct SystemCursor;
struct Skin;
struct SkinClass;
struct SkinStyle;
struct NavigationEvent;
struct BorderView;
struct ButtonView;
struct CanvasView;
struct CheckBoxView;
struct ColorFieldView;
struct ComboBoxView;
struct GridView;
struct HorizontalLineView;
struct HTMLView;
struct ImageMapView;
struct ImageView;
struct LabelView;
struct ListView;
struct MenuBarView;
struct ProgressView;
struct RadioButtonGroupView;
struct RadioButtonView;
struct ScrollView;
struct SliderView;
struct SpinButtonView;
struct SplitterView;
struct TableView;
struct TabView;
struct TextFieldView;
struct ToolButtonView;
struct TreeView;

enum class FocusReason {
    pointer,
    first_view,
    previous_view,
    next_view,
    navigation,
};

enum class ViewFlag {
    visible = 1u << 0,
    mouse_over = 1u << 1,
    default_button = 1u << 2,
    enabled = 1u << 3,
    localized = 1u << 4,
    animated = 1u << 5,
    refreshes_on_hover = 1u << 6,
    sized_by_children = 1u << 7,
    enabled_when_active = 1u << 8,
    content_view = 1u << 9,
    close_button = 1u << 10,
    focusable = 1u << 11,
    no_focus_on_click = 1u << 12,
};

enum class StringValueSource {
    both,
    wide,
    narrow,
};

enum class ViewEvent {
    pressed,
    mouse_down,
    mouse_up,
    mouse_moved,
    double_click,
    action,
    text_changed,
    boolean_value_changed,
    integer_value_changed,
    numeric_value_changed,
    string_value_changed,
    spin_stepped,
    selection_changed,
    item_double_clicked,
    item_primary_clicked,
    item_secondary_clicked,
    selection_confirmed,
    menu_bar_item_selected,
    menu_item_activated,
    menu_item_highlighted,
    menu_item_hovered,
    menu_left,
    menu_right,
    menu_cancelled,
    combo_selection_changed,
    table_selection_changed,
    tree_selection_changed,
    tree_item_double_clicked,
    tree_item_toggled,
    edit_committed,
    drag_started,
    drag_ended,
    cursor_position_changed,
    canvas_resized,
    foreground_color_changed,
    key_setting_alternative_code,
    key_setting_key,
    key_setting_button,
    key_setting_changed,
};

struct View : GUIObject {
    View();
    ~View() override;

    void set_enabled(bool enabled) override;
    bool is_enabled() const override;
    bool press_if_enabled() override;
    void set_disabled_message(char const* text) override;
    bool handle_object_event(ObjectEventData const* data) override;
    char const* skin_class_name() const override;
    void apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) override;
    bool is_in_state(std::int32_t state) const override;
    std::int32_t integer_property(char const* name) const override;
    bool string_property(char const* name, std::string* result) override;
    Window* containing_window() const override;
    View* as_view() override;
    virtual bool mouse_cursor(Point const* point, IntrusivePointer<SystemCursor>* cursor);
    virtual void set_rect(Rect const* requested);
    virtual bool add_child_view(IntrusivePointer<View> const* child);
    virtual bool remove_child_view(View* child);
    virtual bool can_cut() const;
    virtual void cut();
    virtual bool can_copy() const;
    virtual void copy();
    virtual bool can_paste() const;
    virtual void paste();
    virtual bool can_select_all() const;
    virtual void select_all();
    virtual bool boolean_value() const;
    virtual std::int32_t integer_value() const;
    virtual double numeric_value() const;
    virtual void set_boolean_value(bool new_value);
    virtual void set_integer_value(std::int32_t new_value);
    virtual void set_numeric_value(double new_value);
    virtual bool highlights_on_hover() const;
    virtual bool is_default_button_candidate() const;
    virtual void focus_lost(FocusReason reason);
    virtual void focus_gained(FocusReason reason);
    virtual bool accepts_focus();
    virtual Rect visible_screen_rect() const;
    virtual Point visible_screen_end() const;
    virtual void paint(Graphics* graphics);
    virtual void size_changed(Size const* size);
    virtual void page_size_changed(Size const* page);
    virtual void invalidate(Point const* scroll_position, Size const* page_size);
    virtual void prepaint();
    virtual void update(std::int32_t time, float delta);
    virtual void render(GuiRenderer* gui_renderer);
    virtual void mouse_entered();
    virtual void mouse_exited();
    virtual bool mouse_moved(Point const* point);
    virtual bool mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const* modifiers);
    virtual bool mouse_double_click(MouseButton button, Point const* point);
    virtual bool mouse_wheel(WheelMotion const* motion);
    virtual bool key_down(KeyCode key, std::int32_t scan_code, KeyAction action);
    virtual bool character_typed(std::uint32_t character);
    virtual bool navigate(NavigationEvent const* event);
    virtual bool gesture(std::uint32_t gesture, Point const* point, float amount);
    virtual bool activate();
    virtual void child_rect_changed(View* child);
    virtual void child_preferred_size_changed(View* child);
    virtual IntrusivePointer<View> clone();
    virtual ButtonView* as_button_view();
    virtual CanvasView* as_canvas_view();
    virtual ImageView* as_image_view();
    virtual LabelView* as_label_view();
    virtual ScrollView* as_scroll_view();
    virtual CheckBoxView* as_check_box_view();
    virtual TextFieldView* as_text_field_view();
    virtual ListView* as_list_view();
    virtual ColorFieldView* as_color_field_view();
    virtual BorderView* as_border_view();
    virtual ComboBoxView* as_combo_box_view();
    virtual SpinButtonView* as_spin_button_view();
    virtual ImageMapView* as_image_map_view();
    virtual ToolButtonView* as_tool_button_view();
    virtual TreeView* as_tree_view();
    virtual TableView* as_table_view();
    virtual SliderView* as_slider_view();
    virtual ProgressView* as_progress_view();
    virtual RadioButtonGroupView* as_radio_button_group_view();
    virtual RadioButtonView* as_radio_button_view();
    virtual HTMLView* as_html_view();
    virtual TabView* as_tab_view();
    virtual MenuBarView* as_menu_bar_view();
    virtual GridView* as_grid_view();
    virtual HorizontalLineView* as_horizontal_line_view();
    virtual SplitterView* as_splitter_view();
    virtual void broadcast_extra_views(GUIObjectIteratorCallback* callback);
    virtual void text_changed();
    virtual bool set_string_value(char const* text);
    virtual void string_value_changed();

    std::vector<IntrusivePointer<View>> child_views;
    View* parent_view = nullptr;
    Window* window = nullptr;
    double value = 0.0;
    Insets insets;
    std::string tooltip;
    std::string disabled_message;
    std::wstring stored_wide_string_value;
    std::string stored_string_value;
    std::vector<IntrusivePointer<GUIRectElementObject>> elements;
    Rect rect;
    Size minimum_size;
    Size default_size;
    Point child_origin;
    Size preferred_size;
    std::uint32_t background_color = 0xff000000;
    std::uint32_t foreground_color = 0xff000000;
    bool has_focus_position = false;
    Point focus_position;
    Attachment attachment;
    Size padding;
    std::uint32_t flags = static_cast<std::uint32_t>(ViewFlag::visible) | static_cast<std::uint32_t>(ViewFlag::enabled);
    bool horizontal_layout_pending = false;
    bool vertical_layout_pending = false;
    bool laying_out = false;
    bool repaints_on_change = true;
    StringValueSource string_value_source = StringValueSource::both;
    std::uint8_t appearance_option = 0;

    std::string title_text() const;
    std::string& string_value();
    std::wstring& wide_string_value();
    std::string& string_value_for_writing();
    std::wstring& wide_string_value_for_writing();
    void copy_properties(View* target);
    void set_string_value_checked(char const* text);
    void set_text(char const* text);
    void set_text_string(std::string const& text);
    void set_tooltip(std::string const& text);
    void format_shortcut_keys_into_tooltip();
    void swap_tooltip(std::string& text);
    void fire_event(ViewEvent type, std::int32_t argument, Variant const& first, Variant const& second);
    bool fire_checked_event(ViewEvent type, std::int32_t argument, Variant const* first, Variant const* second);
    bool press(bool explain_when_disabled);
    void explain_disabled();
    virtual void set_foreground_color(std::uint32_t color);
    void set_visible(bool visible);
    void set_default_button(bool default_button);
    void set_focuses_on_click(bool focuses);
    void focus_on_click();
    void set_localized(bool localized);
    void set_enabled_when_active(bool enabled_when_active);
    void set_attachment(Attachment const& new_attachment);
    void update_preferred_size();
    void set_sized_by_children(bool enabled, std::int32_t width, std::int32_t height);
    void set_preferred_size(std::int32_t width, std::int32_t height);

    Size client_size() const;
    bool has_focus() const;
    std::int32_t index_of_child_view(View const* child) const;
    IntrusivePointer<View> child_view_at(std::int32_t index) const;
    bool is_shown() const;
    bool contains_view(View const* view) const;
    Rect children_bounds() const;
    bool visible_rect(Rect* result) const;
    void view_to_screen(Point const* point, Point* result) const;
    void screen_to_view(Point const* point, Point* result) const;

    void invalidate_area(Rect const* area);
    void validate_rect(Rect const* area);
    virtual void set_background_color(std::uint32_t color);
    void set_insets(Insets new_insets);
    void set_child_origin(Point const& origin, bool repaint);
    void swap_child_views(std::int32_t first, std::int32_t second);
    void iterate(ViewIteratorCallback* callback);
    void render_recursively(GuiRenderer* gui_renderer);
    void iterate_recursively(ViewIteratorCallback* callback);
    void broadcast(GUIObjectIteratorCallback* callback);
    void broadcast_recursively(GUIObjectIteratorCallback* callback);
    std::string const* tooltip_text();
    bool iterate_while(std::function<bool(View* const&)> const& visitor);
    void scroll_rect_visible(Rect const* area);
    bool parent_scroll_position(Point* position) const;
    void scroll_parent_to(Point const* position);

    void apply_skin_recursively(Skin* applied);

    bool fire_mouse_down(MouseButton button, Point const* point);
    bool fire_mouse_up(MouseButton button, Point const* point);
    bool fire_mouse_moved(Point const* point);
    bool fire_double_click(MouseButton button, Point const* point);
    void set_focused(bool focused);
    void set_window(Window* new_window);
    void set_content_flag(bool content);
    void add_element(GUIRectElementObject* element);
    void set_animated(bool animated);
    void invalidate_on_change();
    void convert_wide_to_narrow();
    void notify_preferred_size_changed();
    void fire_mouse_event(ViewEvent event, MouseButton button, Point point);
    void discard_removed_cell(std::vector<IntrusivePointer<View>>& cells, std::size_t index);
    void add_child(View* child);
    void fire_simple_event(ViewEvent event, std::int32_t argument);
    IntrusivePointer<Window> retained_live_window() const;
    void focus_invalid();
    void place_at_preferred_size(Rect const* requested);
    void place_with_size(Size extent);

private:
    static bool refreshes_on_hover(std::uint32_t flags);
    static Rect element_area(Rect const& view_area, GUIRectElementObject const& element);
    Size clamped_client_size() const;
    bool attach(Rect& area, std::int32_t client_width, std::int32_t client_height);
};

bool enabled_view_accepts_focus(View* view);

struct SkinClass;
struct SkinStyle;
struct Skin;

inline void set_rect(View& view, Rect const& area) {
    view.set_rect(&area);
}

}
