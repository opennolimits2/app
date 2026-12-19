#include "nolimits/force_vector_designer_dialog.hpp"

#include "engine/color.hpp"
#include "engine/gui/font.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/text_format.hpp"
#include "nolimits/units.hpp"

#include <cmath>
#include <cstdint>
#include <string>

namespace nolimits {

namespace {

constexpr auto NEGATIVE_ROUNDING_BIAS_SINGLE = -0.49999988f;
constexpr auto NEGATIVE_ROUNDING_BIAS_DOUBLE = -0x1.ffffffffffffcp-2;

std::uint8_t transparency_alpha(float transparency) {
    if (!(transparency > 0.0f)) {
        return 0xff;
    }
    if (transparency >= 1.0f) {
        return 0;
    }
    auto const scaled = transparency * 255.0f;
    auto const rounded = static_cast<std::int32_t>(scaled + (scaled < 0.0f ? NEGATIVE_ROUNDING_BIAS_SINGLE : 0.5f));
    return static_cast<std::uint8_t>(rounded ^ 0xff);
}

std::uint32_t colored(std::uint32_t base, std::uint8_t alpha) {
    return (base & 0x00ffffffu) | (static_cast<std::uint32_t>(alpha) << 24);
}

}

void ForceVectorDesignerDialog::draw_force_grid(std::int32_t lateral, engine::gui::Graphics* graphics, engine::gui::Rect const* background,
                                                  engine::gui::Rect const* area) {
    if (background->width == 0 || background->height == 0) {
        return;
    }
    graphics->set_color(colored(0, transparency_alpha(design.settings.transparency)));
    graphics->fill_rect(background);
    if (area->width == 0 || area->height == 0) {
        return;
    }
    auto const text_color = colored(0x00bebebe, transparency_alpha(design.settings.transparency));
    auto const font = engine::gui::skin_font(engine::gui::skin(), "standard", false, 0);
    std::string text;
    auto const total_time = design.total_time;
    auto const maximum = lateral != 0 ? design.settings.maximum_horizontal_g_force : design.settings.maximum_vertical_g_force;
    auto const minimum = lateral != 0 ? design.settings.minimum_horizontal_g_force : design.settings.minimum_vertical_g_force;
    if (total_time > 1.0) {
        std::int32_t second = 1;
        auto width_ratio = 1.0 / total_time;
        for (;;) {
            auto const column_offset = width_ratio * static_cast<double>(area->width);
            graphics->set_color(colored(0x00404040, transparency_alpha(design.settings.transparency)));
            auto const x = area->x + static_cast<std::int32_t>(column_offset + (column_offset < 0.0 ? NEGATIVE_ROUNDING_BIAS_DOUBLE : 0.5));
            graphics->draw_line(x, area->y, x, area->y + area->height);
            graphics->set_color(text_color);
            graphics->set_font(font.get());
            text = std::to_string(second);
            text.push_back('s');
            auto const zero_offset = ((0.0 - maximum) / (minimum - maximum)) * static_cast<double>(area->height);
            graphics->print_text(x, area->y + static_cast<std::int32_t>(zero_offset + (zero_offset < 0.0 ? NEGATIVE_ROUNDING_BIAS_DOUBLE : 0.5)),
                                 engine::gui::LabelAlignment::fill, engine::gui::LabelAlignment::start, text);
            ++second;
            if (!(total_time > static_cast<double>(second))) {
                break;
            }
            width_ratio = static_cast<double>(second) / total_time;
        }
    }
    auto const upper = static_cast<std::int32_t>(std::floor(maximum));
    auto const lower = static_cast<std::int32_t>(std::ceil(minimum));
    if (lower > upper) {
        return;
    }
    for (auto level = lower; level != upper + 1; ++level) {
        auto const scaled_level = units::acceleration(static_cast<double>(level));
        auto const offset = ((units::g_force(scaled_level) - maximum) / (minimum - maximum)) * static_cast<double>(area->height);
        auto const y = area->y + static_cast<std::int32_t>(offset + (offset < 0.0 ? NEGATIVE_ROUNDING_BIAS_DOUBLE : 0.5));
        graphics->set_color(colored(level == 0 ? 0x00808080 : 0x00404040, transparency_alpha(design.settings.transparency)));
        graphics->draw_line(area->x, y, area->x + area->width, y);
        graphics->set_color(text_color);
        graphics->set_font(font.get());
        if (level != 0) {
            engine::format_text(text, "%+dg", level);
        } else {
            text.assign("0g");
        }
        graphics->print_text(0, y, engine::gui::LabelAlignment::start, engine::gui::LabelAlignment::fill, text);
    }
}

void ForceVectorDesignerDialog::draw_roll_grid(engine::gui::Graphics* graphics, engine::gui::Rect const* background, engine::gui::Rect const* area) {
    auto const alpha = transparency_alpha(design.settings.transparency);
    auto const font = engine::gui::skin_font(engine::gui::skin(), "standard", false, 0);
    graphics->set_color(colored(0, transparency_alpha(design.settings.transparency)));
    graphics->fill_rect(background);
    auto const text_color = colored(0x00bebebe, alpha);
    auto const absolute = design.settings.absolute_roll;
    auto const maximum = absolute ? design.settings.maximum_absolute_roll : design.settings.maximum_relative_roll;
    auto const minimum = absolute ? design.settings.minimum_absolute_roll : design.settings.minimum_relative_roll;
    std::string text;
    auto const zero_fraction = (0.0 - maximum) / (minimum - maximum);
    auto const height = area->height;
    auto const zero_offset = zero_fraction * static_cast<double>(height);
    auto const total_time = design.total_time;
    if (total_time > 1.0) {
        auto const zero_y = area->y + static_cast<std::int32_t>(zero_offset + (zero_offset < 0.0 ? NEGATIVE_ROUNDING_BIAS_DOUBLE : 0.5));
        std::int32_t second = 1;
        auto width_ratio = 1.0 / total_time;
        for (;;) {
            auto const column_offset = width_ratio * static_cast<double>(area->width);
            graphics->set_color(colored(0x00404040, transparency_alpha(design.settings.transparency)));
            auto const x = area->x + static_cast<std::int32_t>(column_offset + (column_offset < 0.0 ? NEGATIVE_ROUNDING_BIAS_DOUBLE : 0.5));
            graphics->draw_line(x, area->y, x, area->y + area->height);
            graphics->set_color(text_color);
            graphics->set_font(font.get());
            text = std::to_string(second);
            text.push_back('s');
            graphics->print_text(x, zero_y, engine::gui::LabelAlignment::fill, engine::gui::LabelAlignment::start, text);
            ++second;
            if (!(total_time > static_cast<double>(second))) {
                break;
            }
            width_ratio = static_cast<double>(second) / total_time;
        }
    }
    if (height <= 0) {
        return;
    }
    auto const maximum_single = static_cast<float>(maximum);
    auto const minimum_single = static_cast<float>(minimum);
    auto const wanted_step = ((maximum_single - minimum_single) / static_cast<float>(height)) * 20.0f;
    auto const base = static_cast<float>(std::pow(10.0, static_cast<double>(std::floor(std::log10(wanted_step)))));
    auto step = wanted_step > base ? base + base : base;
    step = step < wanted_step ? base * 2.5f : step;
    step = step < wanted_step ? base * 5.0f : step;
    step = step < wanted_step ? base * 10.0f : step;
    auto const lower_ratio = minimum_single / step;
    auto const upper_ratio = maximum_single / step;
    auto const lower_bias = lower_ratio < 0.0f ? NEGATIVE_ROUNDING_BIAS_SINGLE : 0.5f;
    auto const upper_bias = upper_ratio < 0.0f ? NEGATIVE_ROUNDING_BIAS_SINGLE : 0.5f;
    if (!(step > 0.0f)) {
        return;
    }
    auto const first_tick = static_cast<std::int32_t>(lower_ratio + lower_bias);
    auto const last_tick = static_cast<std::int32_t>(upper_ratio + upper_bias);
    if (last_tick <= first_tick) {
        return;
    }
    for (auto tick = first_tick; tick != last_tick + 1; ++tick) {
        auto const tick_alpha = transparency_alpha(design.settings.transparency);
        auto const color_base = tick == 0 ? 0x00808080 : 0x00404040;
        auto const value = static_cast<double>(step * static_cast<float>(tick));
        auto const single_radians = static_cast<float>(value * radians_per_degree);
        auto const roll_value = static_cast<double>(single_radians) * degrees_per_radian;
        auto const roll_minimum = absolute ? design.settings.minimum_absolute_roll : design.settings.minimum_relative_roll;
        auto const roll_maximum = absolute ? design.settings.maximum_absolute_roll : design.settings.maximum_relative_roll;
        auto const offset = ((roll_value - roll_maximum) / (roll_minimum - roll_maximum)) * static_cast<double>(height);
        auto const offset_pixels = static_cast<std::int32_t>(offset + (offset < 0.0 ? NEGATIVE_ROUNDING_BIAS_DOUBLE : 0.5));
        if (offset_pixels < 0 || height < offset_pixels) {
            continue;
        }
        auto const y = area->y + offset_pixels;
        graphics->set_color(colored(color_base, tick_alpha));
        graphics->draw_line(area->x, y, area->x + area->width, y);
        graphics->set_color(text_color);
        graphics->set_font(font.get());
        if (tick == 0) {
            text.assign(absolute ? "0\302\260" : "0\302\260/s");
        } else {
            engine::format_text(text, absolute ? "%+g\302\260" : "%+g\302\260/s", value);
        }
        graphics->print_text(0, y, engine::gui::LabelAlignment::start, engine::gui::LabelAlignment::fill, text);
    }
}

}
