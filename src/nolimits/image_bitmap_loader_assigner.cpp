#include "nolimits/image_bitmap_loader_assigner.hpp"

#include "engine/gui/gui_view.hpp"
#include "engine/gui/image_view.hpp"

#include <new>

namespace nolimits {

ImageBitmapLoaderAssigner::ImageBitmapLoaderAssigner(engine::RefObject* loader)
    : bitmap_loader(engine::IntrusivePointer<engine::RefObject>::retained(loader)) {}

ImageBitmapLoaderAssigner::~ImageBitmapLoaderAssigner() = default;

void ImageBitmapLoaderAssigner::visit(engine::gui::View* view) {
    auto* const image = view->as_image_view();
    if (image == nullptr) {
        return;
    }
    image->set_bitmap_loader(static_cast<engine::gui::BitmapLoader*>(bitmap_loader.get()));
}

}
