#include "engine/gui/tool_button_view.hpp"

#include "engine/bitmap.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_view_creation.hpp"

#include <algorithm>
#include <cstdint>
#include <utility>

namespace engine::gui {
namespace {
constexpr std::int32_t ICON_BORDER = 2;
}

ToolButtonView::ToolButtonView() {
    disabled_color = 0xffffffff;
    disabled_shadow_color = 0xff808080;
    apply_current_skin();
}

ToolButtonView::~ToolButtonView() = default;

IntrusivePointer<View> ToolButtonView::clone() {
    IntrusivePointer<View> result{new ToolButtonView()};
    copy_properties(result.get());
    return result;
}

void ToolButtonView::apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) {
    View::apply_skin_style(skin, skin_class, style);
    auto found = style->find_font("font");
    font = std::move(found);
    style->find_color("disabledColor", &disabled_color);
    style->find_color("disabledShadowColor", &disabled_shadow_color);
}

void ToolButtonView::set_icon(engine::Bitmap* source) {
    auto const available = std::min(source->size.height, rect.height - 5);
    auto const icon_size = std::max(available, 1);
    icons.set_from_bitmap(source, icon_size, icon_size);
    invalidate_area(nullptr);
}

bool ToolButtonView::mouse_button(MouseButton button, bool state, Point const*, KeyModifier const*) {
    if (button != MouseButton::left || !state) {
        return true;
    }
    if (is_enabled()) {
        this->set_boolean_value(!toggles || !this->boolean_value());
    }
    press(true);
    return true;
}

void ToolButtonView::paint(Graphics* graphics) {
    draw_skin(graphics, nullptr);
    auto const* icon = icons.icon(is_enabled());
    auto const interface_scale = integer_scale();
    std::int32_t text_start = 0;
    if (icon != nullptr) {
        auto const offset = View::is_in_state(static_cast<std::int32_t>(State::selected)) ? interface_scale + ICON_BORDER : ICON_BORDER;
        auto const previous_mode = graphics->set_blend_mode(BlendMode::alpha_blend);
        graphics->draw_bitmap(offset, offset, icon);
        graphics->set_blend_mode(previous_mode);
        text_start = interface_scale * 6 + icon->size.width + ICON_BORDER;
    }
    if (wide_text.empty()) {
        return;
    }
    graphics->set_font(font.get());
    auto const half_width = rect.width / 2;
    auto const half_height = rect.height / 2;
    auto const draw_text = [&](std::int32_t x, std::int32_t y, LabelAlignment horizontal_alignment) {
        graphics->draw_wide_text(x, y, horizontal_alignment, LabelAlignment::fill, wide_text.data(), wide_text.size());
    };
    auto const draw_shifted = [&] {
        if (text_start != 0) {
            draw_text(text_start + interface_scale, interface_scale + half_height, LabelAlignment::start);
        } else {
            draw_text(interface_scale + half_width, interface_scale + half_height, LabelAlignment::fill);
        }
    };
    auto const draw_plain = [&] {
        if (text_start != 0) {
            draw_text(text_start, half_height, LabelAlignment::start);
        } else {
            draw_text(half_width, half_height, LabelAlignment::fill);
        }
    };
    if (!is_enabled()) {
        graphics->set_color(disabled_shadow_color);
        draw_shifted();
        graphics->set_color(disabled_color);
        draw_plain();
        return;
    }
    graphics->set_color(foreground_color);
    if (View::is_in_state(static_cast<std::int32_t>(State::selected))) {
        draw_shifted();
    } else {
        draw_plain();
    }
}

char const* ToolButtonView::skin_class_name() const {
    return "toolButton";
}

ToolButtonView* ToolButtonView::as_tool_button_view() {
    return this;
}
}
