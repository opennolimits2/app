#pragma once

#include "engine/bitmap.hpp"
#include "engine/gui/gui_html_view.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/intrusive_pointer.hpp"

namespace engine::gui {
struct HorizontalLineView : View {
    HorizontalLineView();

    char const* skin_class_name() const override;
    IntrusivePointer<View> clone() override;
    HorizontalLineView* as_horizontal_line_view() override;
};
}
