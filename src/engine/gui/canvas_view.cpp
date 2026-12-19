#include "engine/gui/canvas_view.hpp"

#include "engine/bitmap.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_classes.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/gui/gui_window.hpp"

#include <cstdint>

namespace engine::gui {
CanvasView::CanvasView() {
    bitmap.reset(new engine::Bitmap());
    apply_current_skin();
}

CanvasView::~CanvasView() = default;

void CanvasView::apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) {
    View::apply_skin_style(skin, skin_class, style);
    auto color = background_color;
    skin->find_color("background", &color);
    background_color = color;
}

bool CanvasView::handle_object_event(ObjectEventData const* data) {
    auto const type = static_cast<ViewEvent>(data->type);
    if (type == ViewEvent::canvas_resized && bitmap != nullptr) {
        auto const height = rect.height;
        auto const width = rect.width;
        if (height >= 1 && width >= 1) {
            auto const color = background_color;
            for (std::int64_t row = 0; row < height; ++row) {
                for (std::int64_t column = 0; column < width; ++column) {
                    bitmap->pixels[row * bitmap->size.width + column] = color;
                }
            }
        }
    }
    return type == ViewEvent::canvas_resized;
}

void CanvasView::resize_bitmap(Size const* size) {
    if (size->width < 1 || size->height < 1) {
        return;
    }
    bitmap->set_size({.width = size->width, .height = size->height});
    Variant first;
    Variant second;
    fire_checked_event(ViewEvent::canvas_resized, 0, &first, &second);
}

void CanvasView::size_changed(Size const* size) {
    View::size_changed(size);
    resize_bitmap(size);
    invalidate_area(nullptr);
}

void CanvasView::paint(Graphics* graphics) {
    draw_skin(graphics, nullptr);
    if (bitmap->size.width == 0 || bitmap->size.height == 0) {
        return;
    }
    graphics->draw_bitmap_region(0, 0, bitmap.get(), 0, 0, bitmap->size.width, bitmap->size.height);
}

GraphicsPointer CanvasView::create_graphics() {
    GraphicsPointer graphics;
    if (bitmap->size.width == 0 || bitmap->size.height == 0) {
        return graphics;
    }
    graphics.reset(new Graphics(gui_textures_swap_red_and_blue()));
    graphics->allocate_pixels(bitmap->size.width, bitmap->size.height);
    return graphics;
}

void CanvasView::present_graphics(GraphicsPointer& graphics, Rect const* area) {
    if (graphics == nullptr) {
        return;
    }
    if (graphics->width != bitmap->size.width || graphics->height != bitmap->size.height) {
        graphics->release_pixels();
        graphics.reset();
        return;
    }
    graphics->copy_to_bitmap(bitmap.get(), area);
    graphics->release_pixels();
    graphics.reset();
    invalidate_area(area);
}

bool CanvasView::mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const*) {
    if (down) {
        return fire_mouse_down(button, point);
    }
    return fire_mouse_up(button, point);
}

bool CanvasView::mouse_moved(Point const* point) {
    return fire_mouse_moved(point);
}

bool CanvasView::mouse_double_click(MouseButton button, Point const* point) {
    return fire_double_click(button, point);
}

char const* CanvasView::skin_class_name() const {
    return "canvasView";
}

CanvasView* CanvasView::as_canvas_view() {
    return this;
}
}
