#pragma once

#include "engine/gui/view_iterator_callback.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <cstddef>

namespace nolimits {
struct ImageBitmapLoaderAssigner : engine::gui::ViewIteratorCallback {
    explicit ImageBitmapLoaderAssigner(engine::RefObject* loader);
    ~ImageBitmapLoaderAssigner() override;

    engine::IntrusivePointer<engine::RefObject> bitmap_loader;

    void visit(engine::gui::View* view) override;
};

}
