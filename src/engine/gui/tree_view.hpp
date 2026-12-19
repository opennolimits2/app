#pragma once

#include "engine/bitmap.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_html_view.hpp"
#include "engine/gui/gui_rect_element_object.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>
#include <functional>

namespace engine::gui {
struct SelectionGUIRectElementObject;
struct TreeItem;
struct TreeItemIterator;

struct TreeView : View {
    struct TreeViewOpenButton;
    struct TreeViewCloseButton;
    struct TreeViewLastOpenButton;
    struct TreeViewLastCloseButton;
    struct TreeViewLine;
    struct TreeViewItemLine;
    struct TreeViewLastItemLine;

    TreeView(SelectMode mode, bool root_always_open_option);
    ~TreeView() override;

    char const* skin_class_name() const override;
    void apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) override;
    bool accepts_focus() override;
    void paint(Graphics* graphics) override;
    bool mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const* modifiers) override;
    bool mouse_double_click(MouseButton button, Point const* point) override;
    bool key_down(KeyCode key, std::int32_t scan_code, KeyAction action) override;
    TreeView* as_tree_view() override;

    bool root_always_open = false;
    SelectMode select_mode = SelectMode::none;
    IntrusivePointer<TreeItem> root;
    IntrusivePointer<Font> font;
    IntrusivePointer<GUIRectElementObject> open_button;
    IntrusivePointer<GUIRectElementObject> close_button;
    IntrusivePointer<GUIRectElementObject> item_line;
    IntrusivePointer<GUIRectElementObject> line;
    IntrusivePointer<GUIRectElementObject> last_item_line;
    IntrusivePointer<GUIRectElementObject> last_open_button;
    IntrusivePointer<GUIRectElementObject> last_close_button;
    IntrusivePointer<SelectionGUIRectElementObject> selection;
    Size button_size;
    Size item_size;
    std::int32_t text_margin_left = 0;
    std::int32_t text_margin_right = 0;
    Insets content_insets;

    bool keeps_root_open() const;
    void refresh_content_size();
    void set_root_always_open(bool enabled);
    void refresh_layout();
    void set_select_mode(SelectMode mode);
    void fire_item_double_clicked(std::int32_t index);
    void fire_item_toggled(std::int32_t index);
    void fire_selection_changed(std::int32_t index, bool control, bool shift);
    void set_root(TreeItem* new_root);
    IntrusivePointer<TreeItem> root_item() const;
    Size layout_item(std::int32_t x, std::int32_t y, TreeItem* item);
    void scroll_item_visible(std::int32_t index);
    IntrusivePointer<TreeItem> item_at_index(std::int32_t index);
    void reset_item_rects(TreeItem* item);
    std::int32_t paint_item(Graphics* graphics, std::int32_t x, std::int32_t y, TreeItem* item, bool is_root, bool is_last,
                            TreeViewAncestorLink const* ancestors);
    std::int32_t selected_index();
    std::int32_t previous_visible_index(std::int32_t index, IntrusivePointer<TreeItem>* item_slot);
    std::int32_t next_visible_index(std::int32_t index, IntrusivePointer<TreeItem>* item_slot);
    std::int32_t item_index(TreeItem* item);
    std::int64_t deselect_all();
    std::int32_t previous_selected_index(std::int32_t limit);
    std::int32_t next_selected_index(std::int32_t index);
    IntrusivePointer<TreeItem> item_at_point(std::int32_t point_x, std::int32_t point_y, std::int32_t column_x, std::int32_t* row_y, bool* on_button,
                                         TreeItem* item);
    bool iterate(TreeItemIterator* iterator);
    IntrusivePointer<TreeItem> find_item(std::function<bool(RefObject*)> const& predicate);
    bool iterate_with_index(std::function<bool(TreeItem*, std::int32_t)> const& visitor);
    bool index_of_item(std::int32_t* counter, TreeItem* item, TreeItem* target);
    TreeItem* item_at_counter(std::int32_t* counter, std::int32_t index, TreeItem* item);
    bool find_selected_after(std::int32_t after_index, TreeItem* item, std::int32_t* counter);
};
}
