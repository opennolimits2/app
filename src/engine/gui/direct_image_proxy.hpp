#pragma once

#include "engine/gui/directory_listing.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/image_proxy.hpp"
#include "engine/intrusive_pointer.hpp"

namespace engine::gui {
struct DirectImageProxy : ImageProxy {
    explicit DirectImageProxy(Bitmap* source);
    ~DirectImageProxy() override;
    Size image_size() const override;
    IntrusivePointer<engine::Bitmap> bitmap() override;
    char const* text() const override;
    void update() override;

    IntrusivePointer<Bitmap> image;
};
}
