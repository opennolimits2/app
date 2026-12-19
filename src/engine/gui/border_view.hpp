#pragma once

#include "engine/bitmap.hpp"
#include "engine/gui/gui_html_view.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>

namespace engine::gui {
struct BorderView : View {
    BorderView();

    char const* skin_class_name() const override;
    bool add_child_view(IntrusivePointer<View> const* child) override;
    void child_preferred_size_changed(View* child) override;
    IntrusivePointer<View> clone() override;
    BorderView* as_border_view() override;

    BorderType border_type = BorderType::normal;

    void set_content_size(std::int32_t width, std::int32_t height);
    void set_border_type(BorderType type);
};
}
