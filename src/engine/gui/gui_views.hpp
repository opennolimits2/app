#pragma once

#include "engine/bitmap.hpp"
#include "engine/file_path.hpp"
#include "engine/flags.hpp"
#include "engine/gui/bitmap_loader.hpp"
#include "engine/gui/gui_html_view.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_menu_item_icons.hpp"
#include "engine/gui/gui_splitter.hpp"
#include "engine/gui/gui_rect_element_object.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/gui/list_item.hpp"
#include "engine/gui/image_bitmap.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <string>
#include <typeinfo>
#include <vector>

namespace engine {
struct Bitmap;
struct JobState;
}

namespace engine::gui {
struct Font;
struct NavigationEvent;

IntrusivePointer<ImageBitmap> make_image_bitmap(Bitmap* source, bool copies_source);

enum class ImageFlag {
    keep_proportions = 1u << 0,
    low_quality_scale = 1u << 1,
    mouse_events_disabled = 1u << 3,
    alpha_blending_disabled = 1u << 2,
    repeat_mode = 1u << 4,
    hand_cursor = 1u << 5,
    opaque = 1u << 6,
    fix_alpha = 1u << 7,
    inverted = 1u << 8,
};

struct ImageMapEntry {
    std::int32_t value = 0;
    IntrusivePointer<ImageBitmap> image;
};

struct LabelView;

using LinkCallback = bool (*)(LabelView* label, std::string const& link);

enum class BorderType {
    normal,
    normal_with_title,
    small,
    small_with_title,
};

struct NavigationEvent;

enum class TextFieldValueType {
    plain = 0,
    multiline = 1,
    integer = 3,
    number = 4,
};

enum class TextFieldFlag {
    read_only = 1u << 0,
    right_aligned = 1u << 1,
    borderless = 1u << 2,
    display_only = 1u << 3,
    automatic_wrapping = 1u << 4,
    keeps_value_on_focus_loss = 1u << 5,
};

struct FocusBorder;

struct TextFieldStyleRange {
    std::int32_t start = 0;
    std::int32_t length = 0;
    std::uint32_t color = 0;
};

struct RadioButtonView;

std::unique_ptr<ListItem> create_list_item(char const* text);

enum class ListFlag {
    single_selection = 1u << 0,
    multiple_selection = 1u << 1,
    wide_selection = 1u << 2,
    remembers_anchor = 1u << 3,
    horizontal = 1u << 4,
    keeps_selection = 1u << 5,
    confirms_on_focus_lost = 1u << 6,
};

}

template <>
inline constexpr bool is_flag_enum<engine::gui::ListFlag> = true;

namespace engine::gui {

enum class SelectionStep {
    previous,
    next,
};

enum class SelectMode {
    none,
    single,
    multiple,
    custom,
};

struct SelectionGUIRectElementObject;

struct TreeItem;
struct TreeItemIterator;

struct TreeViewAncestorLink {
    TreeViewAncestorLink const* next = nullptr;
    bool has_following_sibling = false;
};

struct PopUpMenu;
struct MenuItem;
struct MenuItemMenu;
struct GUIObjectIteratorCallback;

enum class ResizeEdge {
    top,
    bottom,
    left,
    right,
    top_left,
    bottom_left,
    top_right,
    bottom_right,
};

struct Window::ResizeView : View {
    ResizeView(ResizeEdge resize_edge, bool resize_corner);

    char const* skin_class_name() const override;
    bool mouse_cursor(Point const* point, IntrusivePointer<SystemCursor>* cursor) override;
    bool accepts_focus() override;
    bool mouse_moved(Point const* point) override;
    bool mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const* modifiers) override;
    bool key_down(KeyCode key, std::int32_t scan_code, KeyAction action) override;
    bool navigate(NavigationEvent const* event) override;

    ResizeEdge edge = ResizeEdge::top;
    bool pressed = false;
    bool dragging = false;
    bool corner = false;
    Rect start_content_rect;
    Rect start_rect;
    Point drag_start;

    void resize_window(std::int32_t horizontal_delta, std::int32_t vertical_delta, Rect const* content_rect, Rect const* window_rect);
};

struct Window::CloseButtonView : View {
    CloseButtonView();

    char const* skin_class_name() const override;
    bool accepts_focus() override;
    bool mouse_moved(Point const* point) override;
    bool mouse_button(MouseButton button, bool state, Point const* point, KeyModifier const* modifiers) override;
    bool key_down(KeyCode key, std::int32_t scan_code, KeyAction action) override;
    bool navigate(NavigationEvent const* event) override;
};

struct Window::MoveView : View {
    MoveView();

    char const* skin_class_name() const override;
    bool accepts_focus() override;
    Rect visible_screen_rect() const override;
    Point visible_screen_end() const override;
    bool key_down(KeyCode key, std::int32_t scan_code, KeyAction action) override;
    bool navigate(NavigationEvent const* event) override;

    bool bordered = true;

    void move_window(Point const* position);
};

inline IntrusivePointer<ImageBitmap> create_image_bitmap(Bitmap* source) {
    return make_image_bitmap(source, false);
}

constexpr std::uint32_t image_flag_bit(ImageFlag flag) {
    return static_cast<std::uint32_t>(flag);
}
}
