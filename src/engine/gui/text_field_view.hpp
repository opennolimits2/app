#pragma once

#include "engine/bitmap.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_html_view.hpp"
#include "engine/gui/gui_menu_item_icons.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/text_line_list.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <vector>

namespace engine::gui {
struct FocusBorder;

struct TextFieldView : View {
    struct DrawItem;

    TextFieldView(std::uint32_t new_flags, TextFieldValueType new_value_type);
    ~TextFieldView() override;

    void set_enabled(bool enabled) override;
    char const* skin_class_name() const override;
    void apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) override;
    bool can_cut() const override;
    void cut() override;
    bool can_copy() const override;
    void copy() override;
    bool can_paste() const override;
    void paste() override;
    bool can_select_all() const override;
    void select_all() override;
    std::int32_t integer_value() const override;
    double numeric_value() const override;
    void set_integer_value(std::int32_t new_value) override;
    void set_numeric_value(double new_value) override;
    void focus_lost(FocusReason reason) override;
    void focus_gained(FocusReason reason) override;
    bool accepts_focus() override;
    void paint(Graphics* graphics) override;
    void size_changed(Size const* size) override;
    void update(std::int32_t time, float delta) override;
    bool mouse_moved(Point const* point) override;
    bool mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const* modifiers) override;
    bool mouse_double_click(MouseButton button, Point const* point) override;
    bool mouse_wheel(WheelMotion const* motion) override;
    bool key_down(KeyCode key, std::int32_t scan_code, KeyAction action) override;
    bool character_typed(std::uint32_t character) override;
    bool navigate(NavigationEvent const* event) override;
    IntrusivePointer<View> clone() override;
    TextFieldView* as_text_field_view() override;
    bool set_string_value(char const* text) override;
    void string_value_changed() override;

    IntrusivePointer<DrawItem> draw_item;
    IntrusivePointer<FocusBorder> focus_border;
    IntrusivePointer<Font> font;
    double minimum = -std::numeric_limits<double>::max();
    double maximum = std::numeric_limits<double>::max();
    TextLineList text_lines;
    std::vector<TextFieldStyleRange> style_ranges;
    std::uint64_t known_text_length = 0;
    std::uint32_t flags = 0;
    TextFieldValueType value_type = TextFieldValueType::integer;
    std::uint32_t selection_color = 0xff000000;
    std::uint32_t inactive_selection_color = 0xff000000;
    std::uint32_t text_color = 0xff000000;
    std::uint32_t disabled_text_color = 0xff000000;
    std::uint32_t enabled_background_color = 0xffffffff;
    std::uint32_t disabled_background_color = 0xff000000;
    std::int32_t minimum_integer = INT32_MIN;
    std::int32_t maximum_integer = INT32_MAX;
    std::int32_t cursor_position = 0;
    std::int32_t cursor_column = 0;
    std::int32_t selection_anchor = 0;
    std::int32_t scroll_offset = 0;
    std::int32_t left_padding = 0;
    std::int32_t right_padding = 0;
    std::int32_t vertical_padding = 0;
    std::int32_t skin_inset = 0;
    MenuItemIcons search_icon;
    std::int32_t resize_depth = 0;
    float tab_width = 0.0f;
    std::int32_t drag_anchor = 0;
    std::int32_t blink_time = 0;
    bool caret_visible = false;
    bool selecting = false;
    bool dragging = false;
    bool right_button_pressed = false;
    bool tab_width_cached = false;
    char decimal_point = '.';

    void set_integer_range(std::int32_t new_minimum, std::int32_t new_maximum);
    void set_number_range(double new_minimum, double new_maximum);
    void set_read_only(bool read_only);
    void set_font_object(Font* new_font);
    void set_value_type(TextFieldValueType new_value_type);
    void set_right_aligned(bool right_aligned);
    void set_automatic_wrapping(bool automatic_wrapping);
    void set_focus_impossible(bool focus_impossible);
    void set_border_visible(bool border_visible);
    void set_shows_search_icon(bool shows);
    void set_keeps_value_on_focus_loss(bool keeps_value);
    void update_padding();
    float text_width(wchar_t const* text, std::size_t first, std::size_t last);
    std::int32_t widest_line_width();
    void update_text_size();
    bool caret_line_column(std::int32_t* line, std::int32_t* column, bool lines_end_at_wraps);
    void scroll_to_caret();
    void wrap_text_lines();
    void refresh_text();
    void set_cursor_position(std::int32_t position);
    void remove_rejected_characters(std::wstring& text);
    void clear_style_ranges();
    void add_style_range(std::int32_t start, std::int32_t length, std::uint32_t color);
    std::wstring const& line_at(std::int64_t index) const;
    bool has_flag(TextFieldFlag flag) const;
    void paint_text(Graphics* graphics, bool focused);
    void paint_selection(Graphics* graphics, std::int32_t text_x, std::int32_t text_height, std::int32_t line_step);
    void paint_lines(Graphics* graphics, std::int32_t text_x, std::int32_t line_step);
    void paint_styled_lines(Graphics* graphics, std::int32_t text_x, std::int32_t line_step);
    void paint_caret(Graphics* graphics, std::int32_t text_height);
    void paint_focus_border(Graphics* graphics);
    std::uint32_t style_color(std::int32_t position) const;
    Point caret_point();
    std::int32_t character_index_at(Point const* point);
    void commit_value();
    bool select_whole_text();
    void fire_commit_event();
    std::int32_t line_start();
    void refresh_cursor_column();
    void update_selecting_after_move(bool extend);
    void insert_character(wchar_t character);
    void move_up(bool extend);
    void move_down(bool extend);
    void move_left(bool extend);
    void move_right(bool extend);
    bool cut_selection();
    bool copy_selection();
    bool paste_clipboard();
    IntrusivePointer<SpinButtonView> buddy_spin_button();
    std::wstring const& text_line_at(std::int64_t index) const;
};

struct SpinButtonView;
}
