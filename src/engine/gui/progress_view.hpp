#pragma once

#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_html_view.hpp"
#include "engine/gui/gui_view.hpp"

#include <cstdint>

namespace engine::gui {
struct ProgressView : View {
    explicit ProgressView(bool is_indeterminate);

    char const* skin_class_name() const override;
    void apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) override;
    void set_numeric_value(double new_value) override;
    void paint(Graphics* graphics) override;
    ProgressView* as_progress_view() override;

    Insets bar_insets;
    std::int32_t filled_width = 0;
    std::uint32_t last_repaint = 0;
    std::uint32_t animation_time = 0;
    bool indeterminate = false;

    bool repaint_when_due();
    bool shows_inactive_saturation() const;
    bool repaint_interval_elapsed() const;
};
}
