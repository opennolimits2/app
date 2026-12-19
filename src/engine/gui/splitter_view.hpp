#pragma once

#include "engine/bitmap.hpp"
#include "engine/gui/gui_html_view.hpp"
#include "engine/gui/gui_splitter.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>

namespace engine::gui {
struct SplitterView : View {
    struct VertSplitterBar;
    struct HorzSplitterBar;
    struct CenterSplitterKnob;

    SplitterView();
    ~SplitterView() override;

    char const* skin_class_name() const override;
    void apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) override;
    bool mouse_cursor(Point const* point, IntrusivePointer<SystemCursor>* cursor) override;
    bool add_child_view(IntrusivePointer<View> const* child) override;
    void size_changed(Size const* size) override;
    bool mouse_moved(Point const* point) override;
    bool mouse_button(MouseButton button, bool state, Point const* point, KeyModifier const* modifiers) override;
    SplitterView* as_splitter_view() override;

    IntrusivePointer<VertSplitterBar> vertical_bar;
    IntrusivePointer<HorzSplitterBar> horizontal_bar;
    IntrusivePointer<CenterSplitterKnob> center_knob;
    SplitterMode mode = SplitterMode::single;
    float split_fraction_x = 0.5f;
    float split_fraction_y = 0.5f;
    Point split_position;
    std::int32_t drag_y = 0;
    std::int32_t drag_x = 0;
    SplitterAxis drag_axes{};
    Point last_pointer;
    Size splitter_size;
    SplitterAxis hover_axes{};

    SplitterAxis hit_test(Point const* point) const;
    std::int32_t pane_count() const;
    void layout();
    void set_mode(SplitterMode new_mode);
    void set_split_fractions(float horizontal, float vertical);
    void pane_rect(std::int32_t index, Rect* area) const;
    void set_pane_size(std::int32_t index, Size const* size);
};
}
