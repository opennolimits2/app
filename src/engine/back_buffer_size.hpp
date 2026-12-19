#pragma once

#include <cstdint>

namespace engine::gui {
struct Rect;
struct Size;
}

namespace engine {

struct BackBufferSize {
    std::int32_t width = 0;
    std::int32_t height = 0;

    void fit_viewport(gui::Rect* viewport, gui::Size const* content, bool stretch) const;
    bool fit_scaled_viewport(gui::Rect* viewport, gui::Size const* content) const;
};

}
