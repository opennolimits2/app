#pragma once

#include "engine/bitmap.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/image_view.hpp"
#include "engine/intrusive_pointer.hpp"

namespace nolimits {
struct MenuBackground : engine::gui::Window {
    MenuBackground(engine::gui::WindowStyle const* style, bool cropped);

    void apply_skin(engine::gui::Skin* applied) override;
    void place(engine::gui::Size screen);
    static engine::IntrusivePointer<engine::Bitmap> render(engine::BitmapSize size);

    engine::IntrusivePointer<engine::gui::ImageView> logo;
    bool cropped = true;

private:
    static engine::gui::Rect logo_rect(float backdrop_x, float backdrop_y, float backdrop_width, float backdrop_height);
};
}
