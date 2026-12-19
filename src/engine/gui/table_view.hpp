#pragma once

#include "engine/bitmap.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_html_view.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>
#include <functional>
#include <vector>

namespace engine::gui {
struct SelectionGUIRectElementObject;

struct TableView : View {
    struct HeadingElement;

    struct Row {
        std::int32_t height = 0;
        bool selected = false;
    };

    TableView();
    ~TableView() override;

    char const* skin_class_name() const override;
    void apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) override;
    void paint(Graphics* graphics) override;
    void size_changed(Size const* size) override;
    bool mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const* modifiers) override;
    void child_preferred_size_changed(View* child) override;
    TableView* as_table_view() override;

    std::vector<IntrusivePointer<GUIObject>> headings;
    IntrusivePointer<Font> heading_font;
    std::vector<IntrusivePointer<View>> cells;
    IntrusivePointer<SelectionGUIRectElementObject> selection;
    std::vector<Row> rows;
    std::vector<std::int32_t> column_widths;
    std::int32_t total_width = 0;
    std::int32_t total_height = 0;
    std::int32_t minimum_column_width = 1;
    std::int32_t minimum_row_height = 1;
    std::int32_t spacing = 0;
    std::int32_t heading_height = 0;
    std::uint32_t remain_fill_color = 0xff000000;
    std::uint32_t line_color = 0xff000000;
    Insets heading_insets;
    Insets item_insets;
    bool laying_out = false;
    bool shows_headings = false;
    bool fills_remaining_width = true;
    bool multiple_selection = false;

    void clear();
    void layout();
    void set_column_title(std::int32_t column, char const* title);
    void set_show_headings(bool show);
    void set_minimum_column_width(std::int32_t width);
    void set_minimum_row_height(std::int32_t height);
    void set_cell(View* cell, std::int32_t column, std::int32_t row);
    void set_row_count(std::int32_t count);
    void set_column_count(std::int32_t count);
    void fire_selection_changed();
    std::int32_t selected_row() const;
    void set_multiple_selection(bool enabled);
};
}
