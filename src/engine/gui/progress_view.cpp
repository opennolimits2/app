#include "engine/gui/progress_view.hpp"

#include "engine/color.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/system.hpp"

#include <cmath>
#include <cstdint>

namespace engine::gui {
namespace {
constexpr std::uint32_t ANIMATION_STEP_LIMIT = 0x7d;

std::int32_t wrapped_phase(std::int32_t value, std::int32_t period) {
    auto const remainder = period == 0 ? value : value % period;
    return remainder < 0 ? remainder + period : remainder;
}
}

bool ProgressView::shows_inactive_saturation() const {
    if (View::is_in_state(static_cast<std::int32_t>(State::disabled))) {
        return true;
    }
    auto const* window = this->window;
    if (window == nullptr) {
        return false;
    }
    return window->active == 0 || !is_application_active();
}

bool ProgressView::repaint_interval_elapsed() const {
    return static_cast<std::uint32_t>(System::milliseconds()) - last_repaint >= 20u;
}

void ProgressView::apply_skin_style(Skin* skin, SkinClass* skin_class, SkinStyle const* style) {
    View::apply_skin_style(skin, skin_class, style);
    if (indeterminate) {
        bar_insets = {};
        return;
    }
    style->find_insets("barInsets", &bar_insets, true);
}

void ProgressView::set_numeric_value(double new_value) {
    if (this->numeric_value() == new_value) {
        return;
    }
    auto const narrowed = static_cast<float>(new_value);
    auto const fraction = narrowed > 0.0f ? std::fmin(narrowed, 1.0f) : 0.0f;
    auto const& insets = bar_insets;
    auto const width = rect.width - (insets.left + insets.right);
    auto const filled = round_to_integer(fraction * static_cast<float>(width));
    auto const clamped = filled > 0 ? filled : 0;
    if (clamped == filled_width && this->numeric_value() > 0.0 && repaint_interval_elapsed()) {
        invalidate_area(nullptr);
    }
    View::set_numeric_value(new_value);
}

ProgressView::ProgressView(bool is_indeterminate) {
    indeterminate = is_indeterminate;
    set_enabled_when_active(true);
    apply_current_skin();
}

void ProgressView::paint(Graphics* graphics) {
    if (indeterminate) {
        graphics->set_color(0xf5202020u);
        Rect const area = {.x = 0, .y = 0, .width = rect.width, .height = rect.height};
        graphics->fill_rect(&area);
    } else {
        draw_skin(graphics, nullptr);
    }
    auto const value = this->numeric_value();
    auto const narrowed = static_cast<float>(value);
    auto const fraction = narrowed > 0.0f ? std::fmin(narrowed, 1.0f) : 0.0f;
    auto const& insets = bar_insets;
    auto const filled = round_to_integer(fraction * static_cast<float>(rect.width - (insets.left + insets.right)));
    filled_width = filled > 0 ? filled : 0;
    auto const now = static_cast<std::uint32_t>(System::milliseconds());
    auto const elapsed = now - last_repaint;
    animation_time += elapsed < ANIMATION_STEP_LIMIT ? elapsed : ANIMATION_STEP_LIMIT;
    last_repaint = now;
    auto const inner_height = rect.height - (insets.top + insets.bottom);
    auto const translation = Point{.x = insets.left, .y = insets.top};
    graphics->push_translation(&translation);
    auto const filled_columns = filled_width;
    auto const interface_scale = scale();
    if (shows_inactive_saturation()) {
        graphics->set_saturation(0x46);
    } else if (indeterminate) {
        graphics->set_saturation(0x82);
    }
    if (inner_height >= 1) {
        auto const stripe_period = static_cast<std::int32_t>(interface_scale * 26.0f);
        auto const half_period = stripe_period / 2;
        auto const last_row = static_cast<float>(inner_height - 1);
        auto const phase_shift = static_cast<float>(animation_time) * 0.02f;
        PackedColor upper;
        PackedColor lower;
        auto const draw_row = [&](std::int32_t row, float factor, float row_offset) {
            upper.set_interpolated(0xfffe8b24u, 0xfffe8216u, factor, true);
            lower.set_interpolated(0xfffdcb9du, 0xfffcac67u, factor, true);
            for (std::int32_t column = 0; column < filled_columns; ++column) {
                auto const shifted = round_to_integer(static_cast<float>(column) - phase_shift + row_offset);
                auto const phase = wrapped_phase(shifted, stripe_period);
                graphics->set_color((phase < half_period ? upper : lower).channels);
                graphics->set_pixel(column, row);
            }
        };
        if (inner_height == 1) {
            draw_row(0, 0.5f, last_row);
        } else {
            for (std::int32_t row = 0; row < inner_height; ++row) {
                auto const row_value = static_cast<float>(row);
                draw_row(row, row_value / last_row, row_value);
            }
        }
    }
    graphics->set_saturation(UINT8_MAX);
    graphics->pop_translation();
}

bool ProgressView::repaint_when_due() {
    if (!(this->numeric_value() > 0.0)) {
        return false;
    }
    if (!repaint_interval_elapsed()) {
        return false;
    }
    invalidate_area(nullptr);
    return true;
}

char const* ProgressView::skin_class_name() const {
    return "progressView";
}

ProgressView* ProgressView::as_progress_view() {
    return this;
}
}
