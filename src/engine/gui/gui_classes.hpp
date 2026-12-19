#pragma once

#include "engine/gui/gui_rect_element_object.hpp"
#include "engine/gui/skin_draw_elem_object.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/menu_bar_view.hpp"
#include "engine/gui/scroll_view.hpp"
#include "engine/gui/slider_view.hpp"
#include "engine/gui/spin_button_view.hpp"
#include "engine/gui/splitter_view.hpp"
#include "engine/gui/tab_view.hpp"
#include "engine/gui/table_view.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/gui/tree_view.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/intrusive_pointer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine::gui {
struct TabView::TabElement : GUIRectElementObject {
    char const* skin_class_name() const override;
    bool is_in_state(std::int32_t state) const override;
    Window* containing_window() const override;

    TabView* owner = nullptr;
};

struct SliderView::SliderKnob : GUIRectElementObject {
    char const* skin_class_name() const override;

    bool vertical = false;
};

enum class DrawItemType {
    read_only_background,
    read_only_border,
    background,
    border,
};

struct TextFieldView::DrawItem : GUIRectElementObject {
    char const* skin_class_name() const override;
    std::int32_t integer_property(char const* name) const override;

    DrawItemType draw_type = DrawItemType::read_only_background;
    TextFieldView* text_field = nullptr;
};

struct SpinButtonView::UpButton : GUIRectElementObject {
    char const* skin_class_name() const override;
};

struct SpinButtonView::DownButton : GUIRectElementObject {
    char const* skin_class_name() const override;
};

struct ScrollView::HorzBackgroundScrollBarElement : GUIRectElementObject {
    char const* skin_class_name() const override;
};

struct ScrollView::VertBackgroundScrollBarElement : GUIRectElementObject {
    char const* skin_class_name() const override;
};

struct ScrollView::CornerScrollBarElement : GUIRectElementObject {
    char const* skin_class_name() const override;
};

struct ScrollView::HorzScrollBarElement : GUIRectElementObject {
    char const* skin_class_name() const override;
};

struct ScrollView::VertScrollBarElement : GUIRectElementObject {
    char const* skin_class_name() const override;
};

struct ScrollView::ScrollBarButtonElement : GUIRectElementObject {};

struct ScrollView::ScrollBarButtonLeftElement : ScrollView::ScrollBarButtonElement {
    char const* skin_class_name() const override;
};

struct ScrollView::ScrollBarButtonRightElement : ScrollView::ScrollBarButtonElement {
    char const* skin_class_name() const override;
};

struct ScrollView::ScrollBarButtonUpElement : ScrollView::ScrollBarButtonElement {
    char const* skin_class_name() const override;
};

struct ScrollView::ScrollBarButtonDownElement : ScrollView::ScrollBarButtonElement {
    char const* skin_class_name() const override;
};

struct SplitterView::VertSplitterBar : GUIRectElementObject {
    char const* skin_class_name() const override;
};

struct SplitterView::HorzSplitterBar : GUIRectElementObject {
    char const* skin_class_name() const override;
};

enum class SplitterKnobPosition {
    left_center = 4,
    bottom_center = 5,
    right_center = 6,
    quad_center = 7,
};

struct SplitterView::CenterSplitterKnob : GUIRectElementObject {
    char const* skin_class_name() const override;

    SplitterKnobPosition position = SplitterKnobPosition::left_center;
};

struct TreeView::TreeViewOpenButton : GUIRectElementObject {
    char const* skin_class_name() const override;
};

struct TreeView::TreeViewCloseButton : GUIRectElementObject {
    char const* skin_class_name() const override;
};

struct TreeView::TreeViewLastOpenButton : GUIRectElementObject {
    char const* skin_class_name() const override;
};

struct TreeView::TreeViewLastCloseButton : GUIRectElementObject {
    char const* skin_class_name() const override;
};

struct TreeView::TreeViewLine : GUIRectElementObject {
    char const* skin_class_name() const override;
};

struct TreeView::TreeViewItemLine : GUIRectElementObject {
    char const* skin_class_name() const override;
};

struct TreeView::TreeViewLastItemLine : GUIRectElementObject {
    char const* skin_class_name() const override;
};

struct TableView::HeadingElement : GUIRectElementObject {
    char const* skin_class_name() const override;
};

struct MenuBarView::MenuBarMenu : GUIRectElementObject {
    explicit MenuBarMenu(MenuItemMenu* shown_menu);
    ~MenuBarMenu() override;

    char const* skin_class_name() const override;
    void apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) override;
    bool string_property(char const* name, std::string* result) override;

    Insets item_insets;
    std::int32_t preferred_width = 0;
    std::int32_t preferred_height = 0;
    IntrusivePointer<Font> font;
    IntrusivePointer<MenuItemMenu> menu;
};

struct ComboBoxView::Knob : GUIRectElementObject {
    char const* skin_class_name() const override;
};
}
