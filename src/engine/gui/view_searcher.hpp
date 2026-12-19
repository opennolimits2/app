#pragma once

#include "engine/gui/view_iterator_callback.hpp"
#include "engine/intrusive_pointer.hpp"

namespace engine::gui {
struct View;

struct ViewSearcher : ViewIteratorCallback {
    explicit ViewSearcher(char const* searched_identifier);
    ~ViewSearcher() override;

    IntrusivePointer<View> found_view;
    char const* identifier = nullptr;

    void visit(View* view) override;
};
}
