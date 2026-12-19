#pragma once

#include "engine/gui/view_iterator_callback.hpp"

namespace engine::gui {
struct PrepaintViewsIterator : ViewIteratorCallback {
    void visit(View* view) override;
    bool descends_into(View* view) override;
};
}
