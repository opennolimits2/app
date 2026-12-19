#pragma once

#include "engine/gui/view_iterator_callback.hpp"
#include "engine/intrusive_pointer.hpp"

namespace engine::gui {
struct View;

struct DefaultViewFinder : ViewIteratorCallback {
    ~DefaultViewFinder() override;

    IntrusivePointer<View> found_view;

    void visit(View* view) override;
};
}
