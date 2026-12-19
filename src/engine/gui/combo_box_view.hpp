#pragma once

#include "engine/bitmap.hpp"
#include "engine/gui/border_view.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_html_view.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/list_item.hpp"
#include "engine/gui/list_view.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>

namespace engine::gui {
struct ComboBoxView : View {
    struct Knob;

    ComboBoxView();
    ~ComboBoxView() override;

    void set_enabled(bool enabled) override;
    char const* skin_class_name() const override;
    void apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) override;
    bool is_in_state(std::int32_t state) const override;
    void set_integer_value(std::int32_t index) override;
    bool accepts_focus() override;
    void paint(Graphics* graphics) override;
    bool mouse_moved(Point const* point) override;
    bool mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const* modifiers) override;
    bool key_down(KeyCode key, std::int32_t scan_code, KeyAction action) override;
    bool navigate(NavigationEvent const* event) override;
    IntrusivePointer<View> clone() override;
    ComboBoxView* as_combo_box_view() override;

    IntrusivePointer<Knob> knob;
    IntrusivePointer<Font> font;
    IntrusivePointer<Window> popup;
    IntrusivePointer<ListView> list;
    IntrusivePointer<BorderView> border;
    Size border_size;
    Size knob_size;
    std::uint32_t text_color = 0xff000000;
    std::uint32_t disabled_text_color = 0xff000000;
    std::int32_t text_offset_x = 0;
    std::int32_t text_offset_y = 0;
    std::int32_t selected_index = -1;
    bool opened_by_pointer = false;

    void open_list(bool by_pointer);
    void clear_items(bool refresh);
    void add_item(char const* text, bool refresh);
    void select_item(std::int32_t index, bool notify);
    void refresh_items();
    void insert_item(std::unique_ptr<ListItem> item, bool refresh);
    bool list_event(GUIObject* source, ObjectEventData const* data);
    bool popup_event(Window* source, WindowEvent type, std::int32_t argument, Variant const* first, Variant const* second);
};
}
