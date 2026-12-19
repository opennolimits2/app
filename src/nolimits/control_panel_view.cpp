#include "nolimits/control_panel_view.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui.hpp"

#include <cstdint>

namespace nolimits {

void paint_focus_frame(engine::gui::ImageMapView& image_map_view, engine::gui::Graphics* graphics) {
    image_map_view.engine::gui::ImageView::paint(graphics);
    if (!image_map_view.has_focus()) {
        return;
    }
    engine::gui::Rect const area = {.x = 0, .y = 0, .width = image_map_view.rect.width, .height = image_map_view.rect.height};
    auto const previous_mode = graphics->set_blend_mode(engine::gui::BlendMode::alpha_blend);
    graphics->set_color(0xa0fd935eu);
    auto const radius = static_cast<std::int32_t>(engine::gui::scale() * 3.0f);
    auto const thickness = static_cast<std::int32_t>(engine::gui::scale() + engine::gui::scale());
    graphics->draw_rounded_rect(&area, radius, thickness);
    graphics->set_blend_mode(previous_mode);
}

}
