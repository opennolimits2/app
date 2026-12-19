#pragma once

#include "engine/bitmap.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_html_view.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>
#include <functional>
#include <string>

namespace engine::gui {
struct LabelView;

struct LabelView : View {
    LabelView();
    explicit LabelView(char const* text);
    explicit LabelView(std::string const& text);
    ~LabelView() override;

    char const* skin_class_name() const override;
    void apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) override;
    bool mouse_cursor(Point const* point, IntrusivePointer<SystemCursor>* cursor) override;
    void set_rect(Rect const* requested) override;
    bool highlights_on_hover() const override;
    void paint(Graphics* graphics) override;
    bool mouse_moved(Point const* point) override;
    bool mouse_button(MouseButton button, bool state, Point const* point, KeyModifier const* modifiers) override;
    IntrusivePointer<View> clone() override;
    LabelView* as_label_view() override;
    void text_changed() override;

    IntrusivePointer<Font> font;
    IntrusivePointer<Font> default_font;
    std::string font_name;
    std::string link;
    LinkCallback link_callback = nullptr;
    bool hover_highlight = false;
    LabelAlignment horizontal_alignment = LabelAlignment::start;
    LabelAlignment vertical_alignment = LabelAlignment::start;

    void set_font(char const* name);
    void set_font_object(Font* new_font);
    void set_link(std::string const& new_link, LinkCallback callback);
    std::int32_t text_width() const;
    std::int32_t text_height() const;
    void set_horizontal_alignment(LabelAlignment alignment);
    void set_vertical_alignment(LabelAlignment alignment);
    static bool open_link(LabelView* label, std::string const& link);
};
}
