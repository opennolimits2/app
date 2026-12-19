#pragma once

#include "engine/bitmap.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_html_view.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/list_item.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace engine::gui {
struct SelectionGUIRectElementObject;

struct ListView : View {
    explicit ListView(ListFlag options);
    ~ListView() override;

    char const* skin_class_name() const override;
    void apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) override;
    std::int32_t integer_value() const override;
    void set_integer_value(std::int32_t index) override;
    void focus_lost(FocusReason reason) override;
    void focus_gained(FocusReason reason) override;
    bool accepts_focus() override;
    Rect visible_screen_rect() const override;
    void paint(Graphics* graphics) override;
    bool mouse_moved(Point const* point) override;
    bool mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const* modifiers) override;
    bool mouse_double_click(MouseButton button, Point const* point) override;
    bool key_down(KeyCode key, std::int32_t scan_code, KeyAction action) override;
    bool character_typed(std::uint32_t character) override;
    bool navigate(NavigationEvent const* event) override;
    ListView* as_list_view() override;

    std::vector<std::unique_ptr<ListItem>> items;
    IntrusivePointer<Font> main_font;
    IntrusivePointer<Font> info_font;
    IntrusivePointer<SelectionGUIRectElementObject> selection;
    std::function<void(Graphics*, ListView*, ListItem*)> item_painter;
    std::wstring type_ahead;
    std::uint32_t type_ahead_time = 0;
    Insets item_insets;
    std::int32_t anchor_index = -1;
    ListFlag flags{};
    bool selection_changed = false;

    std::int32_t item_index_at(Point const* point, bool include_separators) const;
    void fire_item_double_clicked(std::int32_t index);
    void fire_item_clicked(MouseButton button, std::int32_t index);
    void move_selection(SelectionStep direction, bool wraps);
    std::int32_t selected_index() const;
    void fire_selection_confirmed();
    void layout();
    ListItem* item(std::int32_t index) const;
    void set_selection_mode(SelectMode mode);
    void set_horizontal(bool horizontal);
    void set_item_insets(Insets const* insets);
    void notify_selection_changed();
    void scroll_item_visible(std::int32_t index);
    void add_item(std::unique_ptr<ListItem> item, bool refresh);
    void set_main_font(char const* style);
    void set_info_font(char const* style);
    void set_keeps_selection(bool enabled);
    void set_selected_index(std::int32_t index, bool update);
    void remove_item(std::int32_t index, bool update);
    void clear_items(bool update);
    void insert_item(std::unique_ptr<ListItem> item, std::int32_t index, bool update);
    void add_separator(bool update);
    void set_wide_selection(bool enabled);
    ListItem* add_text_item(char const* text, bool update);
    std::int32_t selected_indices(std::vector<std::int32_t>* indices);
    void mark_selected_items(std::int32_t selected_index);

    static std::size_t line_end_index(std::wstring const& text);

private:
    std::int32_t rounded_line_spacing() const;
    std::int32_t minimum_info_line_height() const;
    bool deselect_range(std::int32_t from, std::int32_t to);
    bool select_only(std::int32_t count, std::int32_t index);
    bool extend_selection(std::int32_t count, std::int32_t index);
    bool assign_exclusive_selection(std::int32_t count, std::int32_t index);
};
}
