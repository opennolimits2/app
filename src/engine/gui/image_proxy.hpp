#pragma once

#include "engine/bitmap.hpp"
#include "engine/gui/gui_html_view.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>

namespace engine::gui {
struct ImageProxy : RefObject {
    ~ImageProxy() override;
    virtual Size image_size() const = 0;
    virtual IntrusivePointer<engine::Bitmap> bitmap() = 0;
    virtual char const* text() const = 0;
    virtual void update() = 0;

    bool resolved = false;
};
}
