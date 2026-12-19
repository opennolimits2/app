#pragma once

#include "engine/bitmap.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_html_view.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/intrusive_pointer.hpp"

namespace engine::gui {
struct CanvasView : View {
    CanvasView();
    ~CanvasView() override;

    bool handle_object_event(ObjectEventData const* data) override;
    char const* skin_class_name() const override;
    void apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) override;
    void paint(Graphics* graphics) override;
    void size_changed(Size const* size) override;
    bool mouse_moved(Point const* point) override;
    bool mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const* modifiers) override;
    bool mouse_double_click(MouseButton button, Point const* point) override;
    CanvasView* as_canvas_view() override;

    IntrusivePointer<engine::Bitmap> bitmap;

    void resize_bitmap(Size const* size);
    GraphicsPointer create_graphics();
    void present_graphics(GraphicsPointer& graphics, Rect const* area);
};
}
