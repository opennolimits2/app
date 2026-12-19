#include "engine/bitmap.hpp"
#include "engine/gui/canvas_view.hpp"
#include "engine/gui/gui_view_creation.hpp"

namespace engine::gui {

IntrusivePointer<CanvasView> create_canvas_view() {
    return IntrusivePointer<CanvasView>{new CanvasView()};
}
}
