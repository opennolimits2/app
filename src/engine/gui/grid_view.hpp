#pragma once

#include "engine/bitmap.hpp"
#include "engine/gui/gui_html_view.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>

namespace engine::gui {
struct GridView : View {
    GridView();

    char const* skin_class_name() const override;
    bool add_child_view(IntrusivePointer<View> const* child) override;
    bool remove_child_view(View* child) override;
    void size_changed(Size const* size) override;
    GridView* as_grid_view() override;

    std::int32_t column_count = 1;

    void layout();
    void set_column_count(std::int32_t columns);
};
}
