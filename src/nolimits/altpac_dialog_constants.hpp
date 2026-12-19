#pragma once

#include "engine/bitmap.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/image_bitmap.hpp"
#include "engine/gui/image_view.hpp"

#include <cstddef>
#include <cstdint>
#include <new>
#include <vector>

namespace nolimits::altpac {

inline constexpr auto help_page = "pages/altpacwindow.html";
inline constexpr auto cell_format = "%d_%d";
inline constexpr auto CELL_BORDER_FORMAT = "%d_%d.border";

inline void show_bitmap(engine::gui::Window* window, char const* name, engine::Bitmap* bitmap) {
    auto const image_view = window->find_image_view(name);
    if (image_view.get() == nullptr) {
        return;
    }
    auto const image = engine::gui::make_image_bitmap(bitmap, true);
    image_view->set_image(image.get());
}

inline engine::Bitmap* create_bitmap_object() {
    return new engine::Bitmap();
}

}
