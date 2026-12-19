#include "engine/gui/direct_image_proxy.hpp"

#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/image_proxy.hpp"
#include "engine/system.hpp"

namespace engine::gui {
DirectImageProxy::DirectImageProxy(Bitmap* source) : image(IntrusivePointer<Bitmap>::retained(source)) {
    resolved = source != nullptr;
}

DirectImageProxy::~DirectImageProxy() = default;

Size DirectImageProxy::image_size() const {
    if (image.get() == nullptr) {
        return {};
    }
    return {.width = image->size.width, .height = image->size.height};
}

IntrusivePointer<engine::Bitmap> DirectImageProxy::bitmap() {
    return image;
}

char const* DirectImageProxy::text() const {
    return "";
}

void DirectImageProxy::update() {
}
}
