#include "nolimits/environment_river_generator_dialog.hpp"

#include "engine/color.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/canvas_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/job_state.hpp"
#include "nolimits/background_recreation.hpp"
#include "nolimits/main.hpp"
#include "nolimits/wait_cursor_scope.hpp"
#include "engine/file_path.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <new>

namespace nolimits {
namespace {
constexpr std::size_t RIVER_COUNT = 3;
constexpr std::size_t NAME_SIZE = 100;
constexpr double MINIMUM_WIDTH = 1.0;
constexpr double MAXIMUM_WIDTH = 30000.0;
constexpr double MINIMUM_AZIMUTH = 0.0;
constexpr double MAXIMUM_AZIMUTH = 360.0;
constexpr float PREVIEW_BLEND_RADIUS = 12000.0f;
constexpr std::int32_t preview_mode = 0;

void format_river_name(std::array<char, NAME_SIZE>& name, char const* format, std::int32_t index) {
    std::snprintf(name.data(), name.size(), format, index);
}
}

EnvironmentRiverGeneratorDialog::EnvironmentRiverGeneratorDialog(Environment* edited) : generator(nullptr), environment(edited) {
    engine::FilePath const layout_path("base:data/gui/editor/environment/environmentriverswindow.xml");
    load_path(layout_path, true);
    if (edited->generated_background != 0) {
        generator.blends_with_terrain = true;
        generator.blend_tangents[0] = edited->background_inner_fade_slope;
        generator.ground_heights = {1.0f, 1.0f};
        generator.blend_radius = PREVIEW_BLEND_RADIUS;
        generator.blend_half_size = 768.0f - 2.0f;
        generator.blend_threshold = PREVIEW_BLEND_RADIUS;
        generator.blend_tangents[1] = edited->background_outer_fade_slope;
        generator.base_heights = {edited->background_min_height, edited->background_max_height};
        generator.perlin_offsets = {edited->background_perlin_offset_x, edited->background_perlin_offset_z};
        generator.set_perlin_size(edited->background_perlin_size);
        generator.perlin_persistence = edited->background_perlin_persistence;
        auto const count = std::min(static_cast<std::int32_t>(edited->rivers.size()), static_cast<std::int32_t>(RIVER_COUNT));
        for (std::int32_t index = 0; index < count; ++index) {
            rivers[static_cast<std::size_t>(index)] = edited->rivers[static_cast<std::size_t>(index)];
            river_enabled[static_cast<std::size_t>(index)] = 1;
        }
        update_enabled = true;
        update_enabled_states();
    }
}

EnvironmentRiverGeneratorDialog::~EnvironmentRiverGeneratorDialog() = default;

void EnvironmentRiverGeneratorDialog::update_controls() {
    Dialog::update_controls();
    update_enabled_states();
}

void EnvironmentRiverGeneratorDialog::update_enabled_states() {
    auto* const window = this;
    std::array<char, NAME_SIZE> name;
    window->set_view_enabled("update.button", update_enabled);
    for (std::int32_t index = 0; index != static_cast<std::int32_t>(RIVER_COUNT); ++index) {
        auto enabled = false;
        format_river_name(name, "enabled%d.checkbox", index);
        window->get_view_boolean(name.data(), &enabled);
        format_river_name(name, "startwidth%d.textfield", index);
        window->set_view_enabled(name.data(), enabled);
        format_river_name(name, "endwidth%d.textfield", index);
        window->set_view_enabled(name.data(), enabled);
        format_river_name(name, "startazimuth%d.textfield", index);
        window->set_view_enabled(name.data(), enabled);
        format_river_name(name, "endazimuth%d.textfield", index);
        window->set_view_enabled(name.data(), enabled);
        format_river_name(name, "shoreslope%d.textfield", index);
        window->set_view_enabled(name.data(), enabled);
    }
}

void EnvironmentRiverGeneratorDialog::exchange_data(engine::gui::DataExchange* exchange) {
    std::array<char, NAME_SIZE> name;
    for (std::int32_t index = 0; index != static_cast<std::int32_t>(RIVER_COUNT); ++index) {
        auto& river = rivers[static_cast<std::size_t>(index)];
        format_river_name(name, "enabled%d.checkbox", index);
        exchange->check_box(name.data(), &river_enabled[static_cast<std::size_t>(index)]);
        format_river_name(name, "startwidth%d.textfield", index);
        exchange->float_value(name.data(), &river.start_width);
        exchange->validate_number_range_effect(name.data(), MINIMUM_WIDTH, MAXIMUM_WIDTH);
        format_river_name(name, "endwidth%d.textfield", index);
        exchange->float_value(name.data(), &river.end_width);
        exchange->validate_number_range_effect(name.data(), MINIMUM_WIDTH, MAXIMUM_WIDTH);
        format_river_name(name, "startazimuth%d.textfield", index);
        exchange->float_value(name.data(), &river.start_azimuth);
        exchange->validate_number_range_effect(name.data(), MINIMUM_AZIMUTH, MAXIMUM_AZIMUTH);
        format_river_name(name, "endazimuth%d.textfield", index);
        exchange->float_value(name.data(), &river.end_azimuth);
        exchange->validate_number_range_effect(name.data(), MINIMUM_AZIMUTH, MAXIMUM_AZIMUTH);
        format_river_name(name, "shoreslope%d.textfield", index);
        exchange->float_value(name.data(), &river.shore_slope);
        exchange->validate_number_range_effect(name.data(), 0.01, 100.0);
    }
}

bool EnvironmentRiverGeneratorDialog::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::pressed)) {
        if (!source->has_identifier("update.button")) {
            return false;
        }
        update_preview();
        return true;
    }
    if (data->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::boolean_value_changed)) {
        return false;
    }
    std::array<char, NAME_SIZE> name;
    for (std::int32_t index = 0; index != static_cast<std::int32_t>(RIVER_COUNT); ++index) {
        format_river_name(name, "enabled%d.checkbox", index);
        if (source->has_identifier(name.data())) {
            update_enabled_states();
            return true;
        }
    }
    return false;
}

bool EnvironmentRiverGeneratorDialog::confirm_close(engine::gui::DialogResult reason) {
    auto const accepted = Dialog::confirm_close(reason);
    if (reason != engine::gui::DialogResult::accepted || !accepted) {
        return accepted;
    }
    environment->rivers.clear();
    for (std::size_t index = 0; index != RIVER_COUNT; ++index) {
        if (river_enabled[index] != 0 && rivers[index].is_valid()) {
            environment->rivers.push_back(rivers[index]);
        }
    }
    return accepted;
}

void EnvironmentRiverGeneratorDialog::update_preview() {
    if (!transfer_data(true, nullptr)) {
        return;
    }
    engine::JobState job;
    WaitCursorScope const wait_cursor(engine::gui::is_initialized());
    generator.environment_rivers.clear();
    generator.generate_models(&job, nullptr, nullptr, nullptr, nullptr, preview_mode);
    draw_height_preview("left.canvas");
    for (std::size_t index = 0; index != RIVER_COUNT; ++index) {
        if (river_enabled[index] != 0) {
            generator.environment_rivers.push_back(rivers[index]);
        }
    }
    generator.generate_models(&job, nullptr, nullptr, nullptr, nullptr, preview_mode);
    draw_height_preview("right.canvas");
}

void EnvironmentRiverGeneratorDialog::draw_height_preview(char const* canvas_identifier) {
    auto const canvas = find_canvas_view(canvas_identifier);
    if (canvas.get() == nullptr) {
        return;
    }
    auto graphics = canvas->create_graphics();
    if (graphics == nullptr) {
        return;
    }
    auto const width = canvas->rect.width;
    auto const height = canvas->rect.height;
    float inverse_width = 0;
    float inverse_height = 0;
    if (width >= 2) {
        inverse_width = 1.0f / static_cast<float>(width - 1);
    }
    if (height - 1 > 0) {
        inverse_height = 1.0f / static_cast<float>(height - 1);
    }
    if (width >= 1 && height >= 1) {
        for (std::int32_t x = 0; x != width; ++x) {
            auto const scaled_x = inverse_width * static_cast<float>(x);
            auto const unit_x = scaled_x * 2.0f + -1.0f;
            auto const world_x = unit_x * generator.blend_radius;
            auto const absolute_x = std::fabs(world_x);
            for (std::int32_t y = 0; y != height; ++y) {
                auto const scaled_y = inverse_height * static_cast<float>(y);
                auto const unit_y = scaled_y * 2.0f + -1.0f;
                auto const world_z = unit_y * generator.blend_radius;
                auto const raw_height = generator.fractal_noise(world_x, world_z);
                auto const ground_height = generator.ground_height(world_x, raw_height, world_z, true);
                std::uint32_t color = 0;
                if (ground_height <= 0.0f) {
                    color = 0xffff0000;
                } else if (absolute_x <= generator.blend_half_size && std::fabs(world_z) <= generator.blend_half_size) {
                    color = 0xff00ff00;
                } else {
                    auto const shade = (ground_height - generator.base_heights[0]) / (generator.base_heights[1] - generator.base_heights[0]);
                    auto const limited = std::fmin(shade, 1.0f);
                    auto const fraction = shade > 0.0f ? limited : 0.0f;
                    engine::PackedColor packed;
                    packed.set_red_fraction(fraction);
                    packed.set_green_fraction(fraction);
                    packed.set_blue_fraction(fraction);
                    packed.set_alpha(0xff);
                    color = packed.channels;
                }
                graphics->set_color(color);
                graphics->set_pixel(x, y);
            }
        }
    }
    canvas->present_graphics(graphics, nullptr);
}
}
