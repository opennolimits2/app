#include "engine/gui/horizontal_line_view.hpp"

#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/intrusive_pointer.hpp"

namespace engine::gui {
HorizontalLineView::HorizontalLineView() {
    apply_current_skin();
}

char const* HorizontalLineView::skin_class_name() const {
    return "horizontalLine";
}

HorizontalLineView* HorizontalLineView::as_horizontal_line_view() {
    return this;
}

IntrusivePointer<View> HorizontalLineView::clone() {
    auto created = create_horizontal_line_view();
    IntrusivePointer<View> copy{created.release_ownership()};
    copy_properties(copy.get());
    return copy;
}
}
