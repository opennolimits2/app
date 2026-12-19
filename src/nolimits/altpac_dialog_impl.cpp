#include "nolimits/altpac_dialog.hpp"

#include "engine/allege.hpp"
#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/color.hpp"
#include "engine/embedded_bitmap.hpp"
#include "engine/file.hpp"
#include "engine/file_find.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/gui/border_view.hpp"
#include "engine/gui/canvas_view.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_color_dialog.hpp"
#include "engine/gui/gui_default_paths.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_message_dialog.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/spin_button_view.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/job_state.hpp"
#include "engine/lightwave/lightwave_export.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/log_function.hpp"
#include "engine/material.hpp"
#include "engine/matrix.hpp"
#include "engine/model.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/scalar_math.hpp"
#include "engine/shader_program.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/string_tools.hpp"
#include "engine/system.hpp"
#include "engine/text_format.hpp"
#include "engine/vector.hpp"
#include "engine/vertex.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/altpac_dialog_constants.hpp"
#include "nolimits/base_track.hpp"
#include "engine/gui/bitmap_preview_loader.hpp"
#include "nolimits/chosen_files.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/ride.hpp"
#include "nolimits/scene_object_data.hpp"
#include "nolimits/setup_dialog.hpp"
#include "nolimits/track_distance.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_trigger_point.hpp"
#include "nolimits/version.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
void AltpacDialogImpl::initialize_solid_bitmap(engine::IntrusivePointer<engine::Bitmap>& target, engine::gui::Window* target_window, char const* name,
                                                 std::uint32_t color) {
    target.reset(altpac::create_bitmap_object());
    auto* const bitmap = target.get();
    engine::BitmapSize const size{.width = 1, .height = 1};
    bitmap->set_size(size);
    *target->pixels.get() = color;
    altpac::show_bitmap(target_window, name, bitmap);
}

std::int32_t AltpacDialogImpl::closest_choice(std::vector<std::int32_t> const& choices, std::int32_t target) {
    if (choices.empty()) {
        return 0;
    }
    auto found = false;
    std::int32_t best_distance = 0;
    std::int32_t best = 0;
    for (auto const choice : choices) {
        auto const difference = choice - target;
        auto const distance = difference >= 0 ? difference : target - choice;
        auto const accepted = !found || distance < best_distance;
        if (accepted) {
            best = choice;
            best_distance = distance;
        }
        found = found || accepted;
    }
    return best;
}

void AltpacDialogImpl::fill_choices(char const* name, std::vector<std::int32_t> const& choices) {
    auto const combo_box = find_combo_box_view(name);
    if (combo_box.get() == nullptr) {
        return;
    }
    combo_box->clear_items(false);
    for (auto const choice : choices) {
        std::string text;
        engine::format_text(text, "%d", choice);
        combo_box->add_item(text.c_str(), false);
    }
    combo_box->refresh_items();
}

AltpacDialogImpl::AltpacDialogImpl() {
    auto* const window = this;
    engine::FilePath const layout_path("base:data/gui/editor/develop/altpacwindow.xml");
    load_path(layout_path, false);
    window->set_view_string("prefix.textfield", "altpac_");
    window->set_view_boolean("scoleft.checkbox", true);
    window->set_view_boolean("scoright.checkbox", true);
    window->set_view_boolean("scotop.checkbox", false);
    window->set_view_boolean("scobottom.checkbox", false);
    window->set_view_numeric("scowidth.textfield", 0.1);
    window->set_view_numeric("scoheight.textfield", 0.35);
    window->set_view_numeric("scoxoffset.textfield", 0.0);
    window->set_view_numeric("scoyoffset.textfield", 0.0);
    {
        auto const speed_field = window->find_text_field_view("speed.textfield");
        if (speed_field.get() != nullptr) {
            speed_field->set_integer_range(1, 1000);
        }
    }
    {
        auto const speed_spinner = window->find_spin_button_view("speed.spinbutton");
        if (speed_spinner.get() != nullptr) {
            speed_spinner->set_buddy_identifier("speed.textfield");
        }
    }
    mode = AltpacMode::lamps;
    window->set_view_integer("mode.radiogroup", static_cast<std::int32_t>(AltpacMode::lamps));
    initialize_solid_bitmap(bulb_image, window, "bulb.image", 0xff000000);
    initialize_solid_bitmap(off_image, window, "off.image", 0xff000000);
    initialize_solid_bitmap(on_image, window, "on.image", 0xffffffff);
    auto const cell_width = engine::gui::scaled(15);
    auto const cell_height = engine::gui::scaled(15);
    for (std::int32_t y = 0; y != ALTPAC_MAXIMUM_GRID_HEIGHT; ++y) {
        std::int32_t column_offset = 0;
        auto const row_offset = cell_height * y;
        for (std::int32_t x = 0; x != ALTPAC_MAXIMUM_GRID_WIDTH; ++x) {
            auto const callback = window->event_callback_reference();
            auto border = engine::gui::create_border_view();
            border->set_border_type(engine::gui::BorderType::small);
            std::array<char, 0x100> identifier;
            std::snprintf(identifier.data(), identifier.size(), altpac::CELL_BORDER_FORMAT, x, y);
            border->set_identifier(identifier.data());
            border->set_event_callback(callback);
            auto canvas = engine::gui::create_canvas_view();
            std::snprintf(identifier.data(), identifier.size(), altpac::cell_format, x, y);
            canvas->set_identifier(identifier.data());
            canvas->set_event_callback(callback);
            auto const left = column_offset + engine::gui::scaled(10);
            auto const top = engine::gui::scaled(0x82) + row_offset;
            engine::gui::Rect const area{.x = left, .y = top, .width = cell_width, .height = cell_height};
            border->set_rect(&area);
            border->add_child(canvas.get());
            window->content_view_object()->add_child(border.get());
            colors[static_cast<std::size_t>(x)][static_cast<std::size_t>(y)] = 0xffffffff;
            column_offset += cell_width;
        }
    }
    for (std::int32_t value = 1; value != 9; ++value) {
        grid_heights.push_back(value);
    }
    for (std::int32_t value = 1; value != 0x21; ++value) {
        grid_widths.push_back(value);
    }
    grid_width = closest_choice(grid_widths, 8);
    grid_height = closest_choice(grid_heights, 4);
    fill_choices("gridw.combobox", grid_widths);
    fill_choices("gridh.combobox", grid_heights);
    window->set_fires_update_events(true);
    updating_controls = true;
    engine::FilePath const default_path("base:data/altpac/default.nl2altpac");
    load_setup(default_path);
}

AltpacDialogImpl::~AltpacDialogImpl() {
    steps.clear();
    current_step = -1;
    if (preview_window != nullptr) {
        preview_window->hide();
        preview_window.reset();
    }
}

void AltpacDialogImpl::refresh_controls() {
    auto* const window = this;
    auto const previous_updating = updating_controls;
    updating_controls = false;
    std::array<char, 0x100> text;
    std::snprintf(text.data(), text.size(), "Total Frames: %zu", steps.size());
    window->set_view_text("totalsteps.label", text.data());
    auto const lamp_mode = mode == AltpacMode::lamps;
    window->set_view_enabled("step.spinbutton", steps.size() >= 2 && lamp_mode);
    auto const editable = current_step != -1 && lamp_mode;
    window->set_view_enabled("clear.button", editable);
    window->set_view_enabled("fill.button", editable);
    window->set_view_enabled("random.button", editable);
    window->set_view_enabled("rotr.button", editable);
    window->set_view_enabled("rotl.button", editable);
    window->set_view_integer("speed.textfield", speed);
    {
        std::int32_t index = 0;
        for (auto const width : grid_widths) {
            if (width == grid_width) {
                window->set_view_integer("gridw.combobox", index);
                break;
            }
            ++index;
        }
    }
    {
        std::int32_t index = 0;
        for (auto const height : grid_heights) {
            if (height == grid_height) {
                window->set_view_integer("gridh.combobox", index);
                break;
            }
            ++index;
        }
    }
    auto const shown_step = current_step;
    for (std::int32_t y = 0; y != ALTPAC_MAXIMUM_GRID_HEIGHT; ++y) {
        for (std::int32_t x = 0; x != ALTPAC_MAXIMUM_GRID_WIDTH; ++x) {
            auto visible = false;
            if (x < grid_width && y < grid_height) {
                std::uint32_t color = 0xff000000;
                if (mode == AltpacMode::colors) {
                    color = colors[static_cast<std::size_t>(x)][static_cast<std::size_t>(y)];
                } else if (shown_step != -1) {
                    auto const& lamps = steps[static_cast<std::size_t>(shown_step)].lamps;
                    auto const lamp_index = static_cast<std::size_t>(y * grid_width + x);
                    color = !lamps[lamp_index].on ? 0xff000000 : 0xffffffff;
                }
                std::snprintf(text.data(), text.size(), altpac::cell_format, x, y);
                auto const canvas = window->find_canvas_view(text.data());
                if (canvas.get() != nullptr) {
                    auto const enabled = shown_step != -1 || mode == AltpacMode::colors;
                    canvas->set_enabled(enabled);
                    auto graphics = canvas->create_graphics();
                    if (graphics != nullptr) {
                        graphics->set_color(color);
                        engine::gui::Rect const area{.x = 0, .y = 0, .width = canvas->rect.width, .height = canvas->rect.height};
                        graphics->fill_rect(&area);
                        canvas->present_graphics(graphics, nullptr);
                    }
                }
                visible = true;
            }
            std::snprintf(text.data(), text.size(), altpac::CELL_BORDER_FORMAT, x, y);
            window->set_view_visible(text.data(), visible);
        }
    }
    window->set_view_visible("generatelamparray.button", developer_mode_enabled());
    window->set_view_visible("generatespecial.button", developer_mode_enabled());
    window->set_view_enabled("generate.button", !steps.empty());
    window->set_view_enabled("removestep.button", current_step != -1 && lamp_mode);
    window->set_view_enabled("addstep.button", lamp_mode);
    auto const frame = current_step;
    if (frame != -1) {
        std::snprintf(text.data(), text.size(), "Frame: %d", frame + 1);
        window->set_view_text("curstep.label", text.data());
    }
    window->set_view_visible("curstep.label", frame != -1);
    updating_controls = previous_updating;
}

void AltpacDialogImpl::show_preview() {
    if (preview_window == nullptr) {
        engine::JobState job;
        engine::gui::WindowStyle const style{};
        preview_window.reset(engine::gui::create_window(&style).release_ownership());
        engine::FilePath const layout_path("base:data/gui/editor/develop/altpacpreviewwindow.xml");
        auto const loaded = preview_window->load(job, layout_path, nullptr, nullptr);
        if (!loaded) {
            std::string message;
            engine::format_text(message, "FATAL ERROR: Error while creating window: %s\n", job.content().first_error_message.c_str());
            engine::throw_runtime_exception(message);
        }
        last_frame_time = static_cast<std::uint32_t>(engine::System::milliseconds());
    }
    preview_window->show();
    frame_index = 0;
    draw_preview();
}

void AltpacDialogImpl::draw_preview() {
    auto const cell_size = engine::gui::scaled(5);
    if (steps.empty()) {
        return;
    }
    if (!(frame_index < steps.size())) {
        frame_index = 0;
    }
    auto const make_scaled = [&](engine::IntrusivePointer<engine::Bitmap>& target, engine::IntrusivePointer<engine::Bitmap> const& source) {
        target.reset(altpac::create_bitmap_object());
        engine::BitmapSize const size{.width = cell_size, .height = cell_size};
        target->set_size(size);
        source->scale_into(size, true, true, target->pixels.get());
    };
    if (scaled_on_image == nullptr) {
        make_scaled(scaled_on_image, on_image);
    }
    if (scaled_off_image == nullptr) {
        make_scaled(scaled_off_image, off_image);
    }
    auto* const step = steps.data() + frame_index;
    auto const canvas = preview_window->find_canvas_view("canvas");
    if (canvas.get() == nullptr) {
        return;
    }
    auto graphics = canvas->create_graphics();
    if (graphics == nullptr) {
        return;
    }
    auto const height = canvas->rect.height;
    auto const width = canvas->rect.width;
    if (height >= 1 && width >= 1) {
        std::int32_t row = 0;
        for (std::int32_t pixel_y = 0; pixel_y < height; pixel_y += cell_size) {
            auto const color_row = row % grid_height;
            std::int32_t column = 0;
            for (std::int32_t pixel_x = 0; pixel_x < width; pixel_x += cell_size) {
                auto const color_column = column % grid_width;
                auto const lamp_index = static_cast<std::size_t>(grid_width * color_row + color_column);
                if (step->lamps.data()[lamp_index].on) {
                    auto const color = colors[static_cast<std::size_t>(color_column)][static_cast<std::size_t>(color_row)];
                    auto const previous_mode = graphics->set_blend_mode(engine::gui::BlendMode::modulate);
                    graphics->set_color(color);
                    graphics->draw_bitmap(pixel_x, pixel_y, scaled_on_image.get());
                    graphics->set_blend_mode(previous_mode);
                } else {
                    graphics->set_color(0xff000000);
                    engine::gui::Rect const area{.x = pixel_x, .y = pixel_y, .width = cell_size, .height = cell_size};
                    graphics->fill_rect(&area);
                }
                ++column;
            }
            ++row;
        }
    }
    canvas->present_graphics(graphics, nullptr);
}

void AltpacDialogImpl::update(std::int32_t time) {
    auto* const window = preview_window.get();
    if (window == nullptr || !window->shown || window->fading_out) {
        return;
    }
    auto const interval = 1000.0f / static_cast<float>(speed);
    auto const rounding_bias = !(interval >= 0.0f) ? -0.49999988f : 0.5f;
    auto const interval_ticks = static_cast<std::int32_t>(interval + rounding_bias);
    if (static_cast<std::uint32_t>(time) - last_frame_time < static_cast<std::uint32_t>(interval_ticks)) {
        return;
    }
    draw_preview();
    frame_index = frame_index + 1;
    last_frame_time = static_cast<std::uint32_t>(time);
}

void AltpacDialogImpl::fill_step(bool value) {
    if (current_step == -1) {
        return;
    }
    for (auto& lamp : steps[static_cast<std::size_t>(current_step)].lamps) {
        lamp.on = value;
    }
    refresh_controls();
}

void AltpacDialogImpl::randomize_step() {
    if (current_step == -1) {
        return;
    }
    for (auto& lamp : steps[static_cast<std::size_t>(current_step)].lamps) {
        lamp.on = engine::random_fraction() >= 0.5;
    }
    refresh_controls();
}

void AltpacDialogImpl::rotate_step_left() {
    if (current_step == -1 || grid_width < 2) {
        return;
    }
    auto& lamps = steps[static_cast<std::size_t>(current_step)].lamps;
    for (std::int32_t y = 0; y < grid_height; ++y) {
        if (grid_width < 2) {
            continue;
        }
        for (std::int32_t x = 0; x < grid_width - 1; ++x) {
            auto const wrapped = (x + grid_width - 1) % grid_width;
            auto const first = static_cast<std::size_t>(wrapped + grid_width * y);
            auto const second = static_cast<std::size_t>(x + grid_width * y);
            std::swap(lamps.data()[first], lamps.data()[second]);
        }
    }
    refresh_controls();
}

void AltpacDialogImpl::rotate_step_right() {
    if (current_step == -1 || grid_width < 2) {
        return;
    }
    auto& lamps = steps[static_cast<std::size_t>(current_step)].lamps;
    for (std::int32_t y = 0; y < grid_height; ++y) {
        if (grid_width < 2) {
            continue;
        }
        for (std::int64_t x = grid_width;; --x) {
            auto const wrapped = static_cast<std::int32_t>(x % grid_width);
            auto const first = static_cast<std::size_t>(grid_width * y + wrapped);
            auto const second = static_cast<std::size_t>(x + grid_width * y - 1);
            std::swap(lamps.data()[first], lamps.data()[second]);
            if (!(x > 2)) {
                break;
            }
        }
    }
    refresh_controls();
}

void AltpacDialogImpl::add_step() {
    AltpacStep step;
    if (current_step != -1) {
        auto const& source = steps[static_cast<std::size_t>(current_step)];
        step.lamps.assign(source.lamps.begin(), source.lamps.end());
    } else {
        auto const count = static_cast<std::int64_t>(grid_height) * static_cast<std::int64_t>(grid_width);
        if (static_cast<std::int32_t>(count) != 0) {
            step.lamps.resize(static_cast<std::size_t>(count));
        }
    }
    auto const previous_step = static_cast<std::int64_t>(current_step);
    current_step = current_step + 1;
    steps.insert(steps.begin() + previous_step + 1, step);
    refresh_controls();
}

void AltpacDialogImpl::remove_step() {
    if (current_step == -1) {
        return;
    }
    steps.erase(steps.begin() + current_step);
    if (static_cast<std::int64_t>(current_step) == static_cast<std::int64_t>(steps.size())) {
        current_step = current_step - 1;
    }
    refresh_controls();
}

void AltpacDialogImpl::resize_grid(std::int32_t width_index, std::int32_t height_index) {
    auto const new_width = width_index == -1 ? grid_width : grid_widths.data()[width_index];
    auto const new_height = height_index == -1 ? grid_height : grid_heights.data()[height_index];
    if (new_width == grid_width && new_height == grid_height) {
        return;
    }
    std::vector<AltpacLamp> resized;
    auto const count = static_cast<std::int64_t>(new_height * new_width);
    for (auto& step : steps) {
        resized.clear();
        if (static_cast<std::int32_t>(count) != 0) {
            resized.resize(static_cast<std::size_t>(count));
        }
        for (std::int32_t y = 0; y < new_height; ++y) {
            for (std::int32_t x = 0; x < new_width; ++x) {
                auto& lamp = resized.data()[y * new_width + x];
                if (x < grid_width) {
                    auto const row = y < grid_height - 1 ? y : grid_height - 1;
                    lamp.on = step.lamps.data()[row * grid_width + x].on;
                } else {
                    lamp.on = false;
                }
            }
        }
        step.lamps.assign(resized.begin(), resized.end());
    }
    grid_width = new_width;
    grid_height = new_height;
    refresh_controls();
}

void AltpacDialogImpl::update_controls() {
    Dialog::update_controls();
    auto const scale_field = find_text_field_view("scotile.textfield");
    if (scale_field.get() != nullptr) {
        auto* const object = scale_field.get();
        if (object->integer_value() == 0) {
            object->set_integer_value(1);
        }
        scale_field->set_integer_range(1, 0x100);
    }
    refresh_controls();
}

void AltpacDialogImpl::help_requested() {
    HelpBrowser::open_page(altpac::help_page);
}

bool AltpacDialogImpl::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    switch (data->type) {
    case static_cast<std::uint8_t>(engine::gui::ViewEvent::pressed): {
        if (source->has_identifier("addstep.button")) {
            add_step();
            return true;
        }
        if (source->has_identifier("removestep.button")) {
            remove_step();
            return true;
        }
        if (source->has_identifier("generate.button")) {
            generate(false);
            return true;
        }
        if (source->has_identifier("generatelamparray.button")) {
            generate(true);
            return true;
        }
        if (source->has_identifier("generatespecial.button")) {
            AltpacDialog::on_generate_special();
            return true;
        }
        if (source->has_identifier("off.image")) {
            choose_image(source, off_image);
            return true;
        }
        if (source->has_identifier("on.image")) {
            choose_image(source, on_image);
            return true;
        }
        if (source->has_identifier("bulb.image")) {
            choose_image(source, bulb_image);
            return true;
        }
        if (source->has_identifier("load.button")) {
            choose_and_load_setup();
            return true;
        }
        if (source->has_identifier("save.button")) {
            choose_and_save_setup();
            return true;
        }
        if (source->has_identifier("clear.button")) {
            fill_step(false);
            return true;
        }
        if (source->has_identifier("fill.button")) {
            fill_step(true);
            return true;
        }
        if (source->has_identifier("random.button")) {
            randomize_step();
            return true;
        }
        if (source->has_identifier("rotr.button")) {
            rotate_step_right();
            return true;
        }
        if (source->has_identifier("rotl.button")) {
            rotate_step_left();
            return true;
        }
        if (source->has_identifier("preview.button")) {
            show_preview();
            return true;
        }
        return false;
    }
    case static_cast<std::uint8_t>(engine::gui::ViewEvent::mouse_down): {
        if (grid_height < 1 || grid_width < 1) {
            return false;
        }
        for (std::int32_t y = 0; y < grid_height; ++y) {
            for (std::int32_t x = 0; x < grid_width; ++x) {
                std::array<char, 0x100> identifier;
                std::snprintf(identifier.data(), identifier.size(), altpac::cell_format, x, y);
                if (!source->has_identifier(identifier.data())) {
                    continue;
                }
                if (mode == AltpacMode::colors) {
                    if (engine::gui::ColorDialog::choose_color(&colors[static_cast<std::size_t>(x)][static_cast<std::size_t>(y)])) {
                        refresh_controls();
                    }
                    return true;
                }
                if (mode != AltpacMode::lamps || current_step == -1) {
                    return true;
                }
                auto const lamp_index = grid_width * y + x;
                if (lamp_index < 0) {
                    return true;
                }
                auto& lamps = steps[static_cast<std::size_t>(current_step)].lamps;
                if (static_cast<std::size_t>(lamp_index) >= lamps.size()) {
                    return true;
                }
                lamps.data()[lamp_index].on = !lamps.data()[lamp_index].on;
                refresh_controls();
                return true;
            }
        }
        return false;
    }
    case static_cast<std::uint8_t>(engine::gui::ViewEvent::integer_value_changed): {
        if (!updating_controls) {
            return false;
        }
        if (source->has_identifier("gridw.combobox")) {
            resize_grid(data->argument, -1);
            return true;
        }
        if (source->has_identifier("gridh.combobox")) {
            resize_grid(-1, data->argument);
            return true;
        }
        if (source->has_identifier("mode.radiogroup")) {
            mode = static_cast<AltpacMode>(data->argument);
            refresh_controls();
            return true;
        }
        if (source->has_identifier("speed.textfield")) {
            speed = data->argument;
            refresh_controls();
            return true;
        }
        return false;
    }
    case static_cast<std::uint8_t>(engine::gui::ViewEvent::spin_stepped): {
        if (!source->has_identifier("step.spinbutton")) {
            return false;
        }
        if (data->argument >= 1) {
            if (steps.empty()) {
                return true;
            }
            ASSERT(current_step >= 0);
            if (!(steps.size() - 1 <= static_cast<std::uint64_t>(current_step))) {
                current_step = current_step + 1;
                refresh_controls();
            }
            return true;
        }
        auto const previous = current_step - 1;
        if (previous >= 0) {
            current_step = previous;
            refresh_controls();
        }
        return true;
    }
    default:
        return false;
    }
}

namespace {
constexpr std::int32_t MAXIMUM_SPEED = 1000;

constexpr std::int32_t MAXIMUM_SCENE_TILING = 0x100;

constexpr std::int32_t MAXIMUM_BULB_EXTENT = 0x800;

constexpr float MINIMUM_SCENE_SIZE = 0.001f;

constexpr float MAXIMUM_SCENE_EXTENT = 10.0f;

constexpr float MINIMUM_SCENE_OFFSET = -10.0f;

void parse_lamps(char const* text, std::vector<AltpacLamp>& lamps) {
    lamps.clear();
    for (; *text != 0; ++text) {
        lamps.push_back(AltpacLamp{.on = *text == '1', .alpha = 0});
    }
}

std::int32_t limited_power_of_two(std::int32_t extent) {
    auto const limited = extent < MAXIMUM_BULB_EXTENT ? extent : MAXIMUM_BULB_EXTENT;
    if (limited == 0) {
        return limited;
    }
    auto const limit = static_cast<std::uint32_t>(limited);
    std::uint32_t power = 1;
    for (;;) {
        if (power == limit) {
            return limited;
        }
        auto const previous = power;
        power <<= 1;
        if (!(power <= limit)) {
            return static_cast<std::int32_t>(previous & 0x7fffffffu);
        }
    }
}
}

void AltpacDialogImpl::take_embedded_bitmap(engine::gui::Window* target_window, engine::JobState& job, engine::XMLTagElement* tag, char const* tag_name,
                                              char const* view_name, engine::IntrusivePointer<engine::Bitmap>& target) {
    auto const loaded = engine::load_embedded_bitmap(job, tag, tag_name);
    if (loaded.get() == nullptr) {
        return;
    }
    if (loaded.get() != target.get()) {
        target = loaded;
    }
    altpac::show_bitmap(target_window, view_name, loaded.get());
}

void AltpacDialogImpl::add_color_tags(engine::XMLTagElement* setup) const {
    for (std::int32_t y = 0; y < grid_height; ++y) {
        for (std::int32_t x = 0; x < grid_width; ++x) {
            auto const color = colors[static_cast<std::size_t>(x)][static_cast<std::size_t>(y)];
            if (color == 0xffffffffu) {
                continue;
            }
            auto* const tag = setup->add_tag_element("color");
            tag->add_int32_attribute("x", x);
            tag->add_int32_attribute("y", y);
            tag->add_int32_attribute("r", static_cast<std::int32_t>(color & 0xff));
            tag->add_int32_attribute("g", static_cast<std::int32_t>((color >> 8) & 0xff));
            tag->add_int32_attribute("b", static_cast<std::int32_t>((color >> 16) & 0xff));
        }
    }
}

void AltpacDialogImpl::load_setup(engine::FilePath const& path) {
    auto* const window = this;
    auto const previous_updating = updating_controls;
    updating_controls = false;
    engine::JobState job;
    std::string text;
    steps.clear();
    current_step = -1;
    engine::XMLDocument document;
    auto file = job.open_file(path, false);
    if (file != nullptr) {
        auto error = document.load(file.get());
        if (error != nullptr) {
            job.add_error_object("Cannot open altpac file", error);
            error.reset();
        } else if (document.root != nullptr && document.root->name == "root") {
            auto setup_iterator = document.root->tag_elements("altpac");
            auto* const setup = setup_iterator.next();
            if (setup != nullptr) {
                text.clear();
                setup->get_tag_text("prefix", text);
                window->set_view_string("prefix.textfield", text.c_str());
                std::array<std::int32_t, 2> dimensions{1, 1};
                setup->get_tag_int32("dimx", dimensions[0]);
                setup->get_tag_int32("dimy", dimensions[1]);
                grid_width = closest_choice(grid_widths, dimensions[0]);
                grid_height = closest_choice(grid_heights, dimensions[1]);
                setup->get_tag_int32("speed", speed);
                speed = speed < MAXIMUM_SPEED ? speed : MAXIMUM_SPEED;
                speed = speed > 1 ? speed : 1;
                bool checked = false;
                setup->get_tag_bool("generatesco", checked);
                window->set_view_boolean("gensco.checkbox", checked);
                std::int32_t scene_tiling = 1;
                setup->get_tag_int32("scotiling", scene_tiling);
                window->set_view_integer("scotile.textfield", scene_tiling);
                double number = 0;
                if (setup->get_tag_double("scowidth", number)) {
                    window->set_view_numeric("scowidth.textfield", static_cast<double>(static_cast<float>(number)));
                }
                if (setup->get_tag_double("scoheight", number)) {
                    window->set_view_numeric("scoheight.textfield", static_cast<double>(static_cast<float>(number)));
                }
                if (setup->get_tag_double("scoxoffset", number)) {
                    window->set_view_numeric("scoxoffset.textfield", static_cast<double>(static_cast<float>(number)));
                }
                if (setup->get_tag_double("scoyoffset", number)) {
                    window->set_view_numeric("scoyoffset.textfield", static_cast<double>(static_cast<float>(number)));
                }
                if (setup->get_tag_bool("scotop", checked)) {
                    window->set_view_boolean("scotop.checkbox", checked);
                }
                if (setup->get_tag_bool("scobottom", checked)) {
                    window->set_view_boolean("scobottom.checkbox", checked);
                }
                if (setup->get_tag_bool("scoleft", checked)) {
                    window->set_view_boolean("scoleft.checkbox", checked);
                }
                if (setup->get_tag_bool("scoright", checked)) {
                    window->set_view_boolean("scoright.checkbox", checked);
                }
                if (!setup->get_tag_text("scostarttrigger", text)) {
                    text.clear();
                }
                window->set_view_string("starttrigger.textfield", text.c_str());
                if (!setup->get_tag_text("scoendtrigger", text)) {
                    text.clear();
                }
                window->set_view_string("endtrigger.textfield", text.c_str());
                auto step_iterator = setup->tag_elements("step");
                while (auto* const step_tag = step_iterator.next()) {
                    steps.emplace_back();
                    auto& step = steps.back();
                    step_tag->get_text(text);
                    parse_lamps(text.c_str(), step.lamps);
                    auto const count = static_cast<std::int64_t>(grid_height) * static_cast<std::int64_t>(grid_width);
                    step.lamps.resize(static_cast<std::size_t>(count));
                }
                auto color_iterator = setup->tag_elements("color");
                while (auto* const color_tag = color_iterator.next()) {
                    std::int32_t x;
                    std::int32_t y;
                    std::int32_t red;
                    std::int32_t green;
                    std::int32_t blue;
                    if (!color_tag->get_int32_attribute("x", x)) {
                        continue;
                    }
                    if (!color_tag->get_int32_attribute("y", y)) {
                        continue;
                    }
                    if (!color_tag->get_int32_attribute("r", red)) {
                        continue;
                    }
                    if (!color_tag->get_int32_attribute("g", green)) {
                        continue;
                    }
                    auto const has_blue = color_tag->get_int32_attribute("b", blue);
                    if (!(x >= 0 && has_blue)) {
                        continue;
                    }
                    if (x >= grid_width || y < 0 || y >= grid_height) {
                        continue;
                    }
                    auto const clamped_red = std::max(std::min(red, 0xff), 0);
                    auto const clamped_green = std::max(std::min(green, 0xff), 0);
                    auto const clamped_blue = std::max(std::min(blue, 0xff), 0);
                    colors[static_cast<std::size_t>(x)][static_cast<std::size_t>(y)] =
                        static_cast<std::uint32_t>(clamped_red) | (static_cast<std::uint32_t>(clamped_green) << 8) |
                        (static_cast<std::uint32_t>(clamped_blue) << 16) | 0xff000000u;
                }
                if (!steps.empty()) {
                    current_step = 0;
                }
                take_embedded_bitmap(window, job, setup, "offimage", "off.image", off_image);
                take_embedded_bitmap(window, job, setup, "onimage", "on.image", on_image);
                take_embedded_bitmap(window, job, setup, "bulbimage", "bulb.image", bulb_image);
            }
        }
    }
    scaled_on_image.reset();
    scaled_off_image.reset();
    updating_controls = previous_updating;
    refresh_controls();
}

void AltpacDialogImpl::choose_image(engine::gui::GUIObject* source, engine::IntrusivePointer<engine::Bitmap>& target) {
    engine::IntrusivePointer<engine::gui::BitmapPreviewLoader> loader{new engine::gui::BitmapPreviewLoader(true)};
    engine::gui::GuiDefaultPaths::instance().set_default_path_if_absent("nolimits::browsealtpacimage", default_browser_directory());
    engine::FilePath chosen_path;
    {
        engine::FilePath directory;
        auto const flags = engine::gui::FileDialogFlag::open;
        std::vector<engine::FilePath> chosen;
        auto const answer = choose_files(&flags, "Select Image file", nullptr, "nolimits::browsealtpacimage", &directory, bitmap_file_filter(false), &chosen,
                                         loader.get());
        if (answer == engine::gui::DialogResult::accepted && !chosen.empty()) {
            chosen_path.assign(chosen.front());
            engine::JobState job;
            auto const bitmap = engine::load_bitmap(job, chosen_path);
            if (bitmap.get() != nullptr) {
                auto* const previous = target.get();
                if (previous == bulb_image.get()) {
                    engine::BitmapSize const size{.width = limited_power_of_two(previous->size.width),
                                                .height = limited_power_of_two(previous->size.height)};
                    previous->resize(size, true, true);
                }
                altpac::show_bitmap(this, source->identifier.c_str(), bitmap.get());
                if (bitmap.get() != target.get()) {
                    target = bitmap;
                }
            }
        }
    }
    if (target == on_image || target == off_image) {
        scaled_on_image.reset();
        scaled_off_image.reset();
    }
}

void AltpacDialogImpl::choose_and_load_setup() {
    engine::gui::GuiDefaultPaths::instance().set_default_path_if_absent("nolimits::browsealtpacsetup", default_browser_directory());
    ChosenFiles chosen;
    auto const flags = engine::gui::FileDialogFlag::open;
    auto const answer = [&] {
        engine::FilePath directory;
        return choose_files(&flags, "Load Setup file", ".nl2altpac", "nolimits::browsealtpacsetup", &directory, "Altpac Setup File (*.nl2altpac)|*.nl2altpac||", &chosen.files, nullptr);
    }();
    if (answer == engine::gui::DialogResult::accepted) {
        load_setup(chosen.files[0]);
    }
}

void AltpacDialogImpl::choose_and_save_setup() {
    engine::JobState job;
    engine::FilePath path;
    std::string text;
    engine::ErrorObjectReference error;
    engine::gui::GuiDefaultPaths::instance().set_default_path_if_absent("nolimits::browsealtpacsetup", default_browser_directory());
    auto const accepted = [&] {
        engine::FilePath const default_name("setup.nl2altpac");
        return choose_file("Save Setup File", ".nl2altpac", "nolimits::browsealtpacsetup", &default_name, "Altpac Setup File (*.nl2altpac)|*.nl2altpac||", &path, nullptr);
    }();
    if (!accepted) {
        return;
    }
    auto const file = engine::open_normal_file(path);
    if (file == nullptr) {
        return;
    }
    auto* const window = this;
    {
        engine::XMLDocument document;
        document.latin1 = false;
        auto* const root = document.create_root("root");
        auto* const setup = root->add_tag_element("altpac");
        engine::save_embedded_bitmap(job, off_image.get(), "offimage", setup);
        engine::save_embedded_bitmap(job, on_image.get(), "onimage", setup);
        engine::save_embedded_bitmap(job, bulb_image.get(), "bulbimage", setup);
        setup->add_tag_with_int32("dimx", grid_width);
        setup->add_tag_with_int32("dimy", grid_height);
        setup->add_tag_with_int32("speed", speed);
        window->get_view_string("prefix.textfield", &text);
        setup->add_tag_with_text_string("prefix", text);
        auto checked = false;
        window->get_view_boolean("gensco.checkbox", &checked);
        setup->add_tag_with_bool("generatesco", checked);
        std::int32_t scene_tiling = 0;
        window->get_view_integer("scotile.textfield", &scene_tiling);
        scene_tiling = scene_tiling < MAXIMUM_SCENE_TILING ? scene_tiling : MAXIMUM_SCENE_TILING;
        scene_tiling = scene_tiling > 1 ? scene_tiling : 1;
        setup->add_tag_with_int32("scotiling", scene_tiling);
        checked = false;
        window->get_view_boolean("scotop.checkbox", &checked);
        setup->add_tag_with_bool("scotop", checked);
        checked = false;
        window->get_view_boolean("scobottom.checkbox", &checked);
        setup->add_tag_with_bool("scobottom", checked);
        checked = false;
        window->get_view_boolean("scoleft.checkbox", &checked);
        setup->add_tag_with_bool("scoleft", checked);
        checked = false;
        window->get_view_boolean("scoright.checkbox", &checked);
        setup->add_tag_with_bool("scoright", checked);
        float extent = 0;
        window->get_view_float("scowidth.textfield", &extent);
        auto const limited_width = extent > MINIMUM_SCENE_SIZE ? std::fmin(extent, MAXIMUM_SCENE_EXTENT) : MINIMUM_SCENE_SIZE;
        setup->add_tag_with_double("scowidth", static_cast<double>(limited_width));
        extent = 0;
        window->get_view_float("scoheight.textfield", &extent);
        auto const limited_height = extent > MINIMUM_SCENE_SIZE ? std::fmin(extent, MAXIMUM_SCENE_EXTENT) : MINIMUM_SCENE_SIZE;
        setup->add_tag_with_double("scoheight", static_cast<double>(limited_height));
        extent = 0;
        window->get_view_float("scoxoffset.textfield", &extent);
        auto const limited_x_offset = extent > MINIMUM_SCENE_OFFSET ? std::fmin(extent, MAXIMUM_SCENE_EXTENT) : MINIMUM_SCENE_OFFSET;
        setup->add_tag_with_double("scoxoffset", static_cast<double>(limited_x_offset));
        extent = 0;
        window->get_view_float("scoyoffset.textfield", &extent);
        auto const limited_y_offset = extent > MINIMUM_SCENE_OFFSET ? std::fmin(extent, MAXIMUM_SCENE_EXTENT) : MINIMUM_SCENE_OFFSET;
        setup->add_tag_with_double("scoyoffset", static_cast<double>(limited_y_offset));
        {
            std::string trigger;
            window->get_view_string("starttrigger.textfield", &trigger);
            setup->add_tag_with_text_taking_string("scostarttrigger", trigger);
        }
        {
            std::string trigger;
            window->get_view_string("endtrigger.textfield", &trigger);
            setup->add_tag_with_text_taking_string("scoendtrigger", trigger);
        }
        for (auto const& step : steps) {
            text.clear();
            for (auto const& lamp : step.lamps) {
                text.push_back(lamp.on ? '1' : '0');
            }
            setup->add_tag_with_text_string("step", text);
        }
        if (grid_height >= 1 && grid_width >= 1) {
            add_color_tags(setup);
        }
        document.format(" ");
        error = document.save(file.get());
    }
    if (error != nullptr) {
        job.add_error_object("Cannot save setup file", error);
    }
}

namespace {
constexpr std::int32_t MAXIMUM_OFF_MAP_EXTENT = 0x2000;

constexpr float CHANNEL_MAXIMUM = 255.0f;

constexpr std::int32_t MAXIMUM_OFF_EXTENT = 0x800;

constexpr auto bulb_program_options = engine::ShaderProgramOption::diffuse | engine::ShaderProgramOption::specular |
                                      engine::ShaderProgramOption::shininess | engine::ShaderProgramOption::bump_reflection;

constexpr auto animated_program_options = engine::ShaderProgramOption::linear_shading | engine::ShaderProgramOption::linear_rgb_to_gamma;

constexpr std::uint16_t bulb_texture_flags = 0x7;

constexpr std::uint16_t scene_texture_flags_power_of_two = 0xd;

constexpr std::uint16_t scene_texture_flags = 0xf;
}

float AltpacDialogImpl::channel_fraction(std::uint32_t color, std::uint32_t shift) {
    return static_cast<float>((color >> shift) & 0xff) / CHANNEL_MAXIMUM;
}

float AltpacDialogImpl::blended_channel(std::uint32_t lamp_color, std::uint32_t bulb_color, std::uint32_t off_color, std::uint32_t shift) {
    auto const lamp = channel_fraction(lamp_color, shift);
    auto const bulb = channel_fraction(bulb_color, shift);
    auto const off = channel_fraction(off_color, shift);
    auto const inverse = 1.0f - off;
    auto const covered = lamp * off;
    auto const mixed = inverse + covered;
    return bulb * mixed;
}

std::int32_t AltpacDialogImpl::floor_power_of_two(std::int32_t extent) {
    return static_cast<std::int32_t>(std::bit_floor(static_cast<std::uint32_t>(extent)));
}

void AltpacDialogImpl::reduce_extent(std::int32_t cells, std::int32_t& candidate, std::int32_t& total) {
    auto remaining = engine::wrapped_sum(candidate, 1);
    auto const upper = engine::wrapped_product(cells, remaining);
    auto const base = engine::wrapped_product(cells, candidate);
    std::int32_t accumulated = 0;
    std::int32_t next = 0;
    for (;;) {
        auto const previous = remaining;
        remaining = engine::wrapped_sum(remaining, -1);
        next = engine::wrapped_sum(accumulated, -cells);
        if (previous == 2) {
            break;
        }
        auto const extent = engine::wrapped_sum(base, accumulated);
        accumulated = next;
        if (!(extent > MAXIMUM_OFF_MAP_EXTENT)) {
            break;
        }
    }
    candidate = remaining;
    total = engine::wrapped_sum(upper, next);
}

std::string AltpacDialogImpl::identifier_prefix() const {
    std::string prefix;
    get_view_string("prefix.textfield", &prefix);
    for (auto index = prefix.size(); index != 0; --index) {
        if (!engine::is_identifier_character(prefix[index - 1], false)) {
            prefix.erase(index - 1, 1);
        }
    }
    return prefix;
}

void AltpacDialogImpl::fill_step_bitmap(bool lamp_array_only, AltpacStep const* step, engine::Bitmap* bitmap) const {
    auto const bitmap_width = bitmap->size.width;
    auto const bitmap_height = bitmap->size.height;
    bitmap->fill(0xff000000);
    if (grid_width == 0 || grid_height == 0) {
        return;
    }
    auto const columns = grid_width < bitmap_width ? grid_width : bitmap_width;
    auto const rows = grid_height < bitmap_height ? grid_height : bitmap_height;
    if (rows < 1 || columns < 1) {
        return;
    }
    for (std::int32_t row = 0; row != rows; ++row) {
        auto const target_row = static_cast<std::int64_t>(engine::wrapped_sum(bitmap_height - 1, -row));
        for (std::int32_t column = 0; column != columns; ++column) {
            auto const lamp_index = engine::wrapped_sum(engine::wrapped_product(row, grid_width), column);
            auto const alpha = step->lamps.data()[lamp_index].alpha;
            engine::PackedColor color{.channels = colors[static_cast<std::size_t>(column)][static_cast<std::size_t>(row)]};
            if (lamp_array_only) {
                color.set_alpha(alpha);
            } else {
                if (alpha != 0xff) {
                    if (alpha == 0) {
                        color.channels = 0xff000000;
                    } else {
                        engine::Vector3<float> fractions;
                        color.linear_rgb_fractions(fractions);
                        auto const factor = static_cast<float>(alpha) / CHANNEL_MAXIMUM;
                        fractions.x = fractions.x * factor;
                        fractions.y = fractions.y * factor;
                        fractions.z = factor * fractions.z;
                        color.set_from_linear_rgb(fractions);
                    }
                }
                color.set_alpha(0xff);
            }
            bitmap->pixels[target_row * static_cast<std::int64_t>(bitmap->size.width) + column] = color.channels;
        }
    }
}

void AltpacDialogImpl::build_off_map(engine::Bitmap* result, std::int32_t columns, std::int32_t rows) const {
    if (columns == 0 || rows == 0) {
        return;
    }
    auto const result_size = result->size;
    auto scaled_bulb = engine::create_bitmap();
    auto scaled_off = engine::create_bitmap();
    auto const bulb_width = bulb_image->size.width;
    auto const bulb_height = bulb_image->size.height;
    auto const off_width = off_image->size.width;
    auto const off_height = off_image->size.height;
    auto candidate_width = bulb_width > off_width ? bulb_width : off_width;
    std::int32_t total_width = 0;
    reduce_extent(columns, candidate_width, total_width);
    auto candidate_height = bulb_height > off_height ? bulb_height : off_height;
    std::int32_t total_height = 0;
    reduce_extent(rows, candidate_height, total_height);
    engine::log_notice("OffMapGrid: %d x %d\n", columns, rows);
    engine::log_notice("Input: %d x %d\n", candidate_width, candidate_height);
    engine::BitmapSize const scaled_size{.width = candidate_width, .height = candidate_height};
    scaled_bulb->set_size(scaled_size);
    scaled_off->set_size(scaled_size);
    bulb_image->scale_into(scaled_size, true, true, scaled_bulb->pixels.get());
    off_image->scale_into(scaled_size, true, true, scaled_off->pixels.get());
    auto composed = engine::create_bitmap();
    composed->set_size({.width = total_width, .height = total_height});
    if (total_height >= 1 && total_width >= 1) {
        for (std::int32_t y = 0; static_cast<std::uint32_t>(y) < static_cast<std::uint32_t>(total_height); ++y) {
            auto const cell_row = y / candidate_height;
            auto const local_y = y - engine::wrapped_product(cell_row, candidate_height);
            auto const color_row = engine::wrapped_sum(~cell_row, rows);
            for (std::int32_t x = 0; static_cast<std::uint32_t>(x) < static_cast<std::uint32_t>(total_width); ++x) {
                auto const cell_column = x / candidate_width;
                auto const local_x = x - engine::wrapped_product(cell_column, candidate_width);
                auto const lamp_color = colors[static_cast<std::size_t>(cell_column)][static_cast<std::size_t>(color_row)];
                auto const bulb_color = scaled_bulb->pixels[static_cast<std::int64_t>(scaled_bulb->size.width) * local_y + local_x];
                auto const off_color = scaled_off->pixels[static_cast<std::int64_t>(scaled_off->size.width) * local_y + local_x];
                engine::PackedColor color;
                color.set_red_fraction(blended_channel(lamp_color, bulb_color, off_color, 0));
                color.set_green_fraction(blended_channel(lamp_color, bulb_color, off_color, 8));
                color.set_blue_fraction(blended_channel(lamp_color, bulb_color, off_color, 16));
                color.set_alpha(0xff);
                color.set_alpha(static_cast<std::uint8_t>(bulb_color >> 24));
                composed->pixels[static_cast<std::int64_t>(y) * composed->size.width + x] = color.channels;
            }
        }
    }
    composed->scale_into(result_size, true, true, result->pixels.get());
}

void AltpacDialogImpl::delete_existing_files(engine::FilePath const& directory) {
    auto pattern = identifier_prefix();
    pattern.push_back('*');
    auto found = engine::System::find_files(directory, pattern.c_str(), true);
    if (found.get() == nullptr) {
        return;
    }
    std::string message = "There are some existing files with prefix='";
    message.append(identifier_prefix());
    message.append("' in '");
    std::string directory_text;
    directory.get_text(directory_text);
    message.append(directory_text);
    message.append("'. Delete all existing files?");
    auto const buttons = engine::gui::MessageDialogFlag::yes_no | engine::gui::MessageDialogFlag::warning_icon;
    if (engine::gui::MessageDialog::show_modal(application_name, message.c_str(), &buttons) != engine::gui::DialogResult::answered_yes) {
        return;
    }
    for (auto* entry = found.get(); entry != nullptr; entry = entry->next.get()) {
        if (entry->type == engine::FileFindType::file) {
            engine::FilePath entry_path;
            entry_path.text = entry->path;
            engine::System::remove_file(entry_path);
        }
    }
}

void AltpacDialogImpl::generate(bool lamp_array_only) {
    engine::JobState job;
    if (steps.empty()) {
        return;
    }
    if (lamp_array_only) {
        if (!std::has_single_bit(static_cast<std::uint32_t>(grid_width)) || !std::has_single_bit(static_cast<std::uint32_t>(grid_height))) {
            engine::log_warning("Grid Size is not power of 2 resolution\n");
            return;
        }
    }
    auto* const window = this;
    engine::gui::GuiDefaultPaths::instance().set_default_path_if_absent("nolimits::browsealtpacfolder", default_browser_directory());
    engine::FilePath chosen;
    {
        engine::FilePath initial;
        if (!choose_folder_dialog("Select Output Folder", "nolimits::browsealtpacfolder", &initial, &chosen)) {
            return;
        }
    }
    engine::FilePath directory(std::move(chosen));
    delete_existing_files(directory);
    WaitCursorScope const wait_cursor(engine::gui::is_initialized());
    auto const prefix = identifier_prefix();
    std::string lamp_array_name;
    engine::FilePath lamp_array_path;
    if (lamp_array_only) {
        lamp_array_path.assign(directory);
        engine::format_text(lamp_array_name, "%sbulbs%dx%d.lwo", prefix.c_str(), grid_width, grid_height);
        lamp_array_path.append_component(lamp_array_name.c_str());
        generate_altpac_bulb_model(job, lamp_array_path, grid_width, grid_height);
    } else {
        auto generate_scene = false;
        window->get_view_boolean("gensco.checkbox", &generate_scene);
        if (generate_scene) {
            generate_scene_object(job, directory);
        }
    }
    for (auto& step : steps) {
        for (auto& lamp : step.lamps) {
            lamp.alpha = lamp.on ? 0xff : 0;
        }
    }
    std::string step_name;
    engine::FilePath file_path;
    engine::IntrusivePointer<engine::File> file;
    auto const has_alpha = on_image->alpha_type() != engine::AlphaType::opaque;
    std::vector<AltpacStep*> unique_steps;
    for (auto& step : steps) {
        if (unique_steps.empty()) {
            step.unique_index = unique_steps.size();
            unique_steps.push_back(&step);
            continue;
        }
        if (step.lamps.empty()) {
            step.unique_index = unique_steps.front()->unique_index;
            continue;
        }
        auto matched = static_cast<AltpacStep*>(nullptr);
        for (auto* const candidate : unique_steps) {
            auto equal = true;
            for (std::size_t index = 0; index != step.lamps.size() && equal; ++index) {
                equal = candidate->lamps.data()[index].alpha == step.lamps.data()[index].alpha;
            }
            if (equal) {
                matched = candidate;
                break;
            }
        }
        if (matched != nullptr) {
            step.unique_index = matched->unique_index;
            continue;
        }
        step.unique_index = unique_steps.size();
        unique_steps.push_back(&step);
    }
    auto saver = engine::create_png_bitmap_loader_and_saver(false);
    auto bitmap = engine::create_bitmap();
    bitmap->set_size({.width = grid_width, .height = grid_height});
    auto const saves_alpha = lamp_array_only || has_alpha;
    for (auto* const step : unique_steps) {
        fill_step_bitmap(lamp_array_only, step, bitmap.get());
        auto const extension = saver->extension();
        engine::format_text(step_name, "%s%zu%s", prefix.c_str(), static_cast<std::size_t>(step->unique_index), extension);
        file_path.assign(directory);
        file_path.append_component(step_name.c_str());
        file = engine::open_normal_file(file_path);
        if (file == nullptr) {
            continue;
        }
        if (!file->open_for_writing()) {
            continue;
        }
        engine::log_notice("Generating: %s\n", file_path.text.c_str());
        saver->save(file.get(), bitmap.get(), saves_alpha ? engine::BitmapSaveLayout::rgba : engine::BitmapSaveLayout::rgb, 0xff);
        file->close();
    }
    if (on_image != nullptr) {
        file_path.assign(directory);
        file_path.append_component(identifier_prefix().c_str());
        file_path.append("glow.png");
        auto glow_saver = engine::create_png_bitmap_loader_and_saver(false);
        auto glow_bitmap = engine::create_bitmap();
        glow_bitmap->assign(*on_image);
        glow_saver->save_to_file(glow_bitmap.get(), file_path, false, false, 0xff);
    }
    std::int32_t tile_columns = 1;
    std::int32_t tile_rows = 1;
    if (grid_height >= 1) {
        auto rows_uniform = true;
        for (std::int32_t row = 0; row < grid_height && rows_uniform; ++row) {
            for (std::int32_t column = 1; column < grid_width; ++column) {
                if (colors[static_cast<std::size_t>(column)][static_cast<std::size_t>(row)] !=
                    colors[0][static_cast<std::size_t>(row)]) {
                    rows_uniform = false;
                    break;
                }
            }
        }
        auto columns_uniform = true;
        for (std::int32_t row = 1; row < grid_height && columns_uniform; ++row) {
            for (std::int32_t column = 0; column < grid_width; ++column) {
                if (colors[static_cast<std::size_t>(column)][static_cast<std::size_t>(row)] !=
                    colors[static_cast<std::size_t>(column)][static_cast<std::size_t>(row - 1)]) {
                    columns_uniform = false;
                    break;
                }
            }
        }
        tile_columns = rows_uniform ? 1 : grid_width;
        tile_rows = columns_uniform ? 1 : grid_height;
    }
    if (!lamp_array_only) {
        file_path.assign(directory);
        file_path.append_component(identifier_prefix().c_str());
        file_path.append("off.png");
        std::int32_t width;
        std::int32_t height;
        if (tile_columns < tile_rows) {
            auto const total_height = off_image->size.height * tile_rows;
            height = total_height < MAXIMUM_OFF_EXTENT ? total_height : MAXIMUM_OFF_EXTENT;
            width = height / (tile_rows / tile_columns);
        } else {
            auto const total_width = off_image->size.width * tile_columns;
            width = total_width < MAXIMUM_OFF_EXTENT ? total_width : MAXIMUM_OFF_EXTENT;
            height = width / (tile_columns / tile_rows);
        }
        width = floor_power_of_two(width > 1 ? width : 1);
        height = floor_power_of_two(height > 1 ? height : 1);
        auto off_bitmap = engine::create_bitmap();
        off_bitmap->set_size({.width = width, .height = height});
        build_off_map(off_bitmap.get(), tile_columns, tile_rows);
        saver->save_to_file(off_bitmap.get(), file_path, false, false, 0xff);
    }
    file_path.assign(directory);
    file_path.append_component(identifier_prefix().c_str());
    file_path.append("list.txt");
    file = engine::open_normal_file(file_path);
    if (file != nullptr && file->open_for_writing()) {
        for (auto const& step : steps) {
            auto const extension = saver->extension();
            engine::format_text(step_name, "%s%zu%s", prefix.c_str(), static_cast<std::size_t>(step.unique_index), extension);
            file->write_string(step_name, false);
            file->write("\r\n", 2, 1);
        }
        file->close();
    }
    if (lamp_array_only) {
        file_path.assign(directory);
        file_path.append_component("bulb.png");
        {
            engine::FilePath const source("base:data/experimental/lamptool/bulb.png");
            engine::copy_file(job, source, file_path);
        }
        file_path.assign(directory);
        file_path.append_component("bulb_normal.png");
        {
            engine::FilePath const source("base:data/experimental/lamptool/bulb_normal.png");
            engine::copy_file(job, source, file_path);
        }
    }
    auto program = engine::make_shader_program();
    program->description.assign("Generated with ALTPaC");
    if (lamp_array_only) {
        program->set_color_from_bump_lighting();
        program->specular_color = {1.0f, 1.0f, 1.0f};
        program->diffuse_color = {1.0f, 0.0f, 0.0f};
        program->options |= bulb_program_options;
        program->shininess = 42.0f;
        program->fresnel_variable = 0.6f;
        program->fresnel_constant = 0.03f;
        auto* const bulb_unit = program->tex_unit(0);
        bulb_unit->set_tc_gen_base();
        file_path.assign(directory);
        file_path.append_component("bulb.png");
        bulb_unit->set_map(file_path);
        auto* const normal_unit = program->tex_unit(1);
        normal_unit->set_tc_gen_base();
        file_path.assign(directory);
        file_path.append_component("bulb_normal.png");
        normal_unit->set_map(file_path);
        normal_unit->set_bump_normal_gloss();
        auto* const animated_unit = program->tex_unit(2);
        animated_unit->set_tc_gen_lightmap_coord();
        animated_unit->texture_flags |= bulb_texture_flags;
        animated_unit->wrap_mode = engine::WrapMode::clamp;
        program->options |= animated_program_options;
        program->shader_core.assign("tmp0 = mul(tex2, 0.5);\nresult = mul(tex0, tmp0);\nemission = mul(tex2.a, tex2);\n");
        std::vector<engine::FilePath> frames;
        frames.reserve(steps.size());
        for (auto const& step : steps) {
            auto const extension = saver->extension();
            engine::format_text(step_name, "%s%zu%s", prefix.c_str(), static_cast<std::size_t>(step.unique_index), extension);
            file_path.assign(directory);
            file_path.append_component(step_name.c_str());
            frames.push_back(file_path);
        }
        animated_unit->set_animated_map(static_cast<float>(speed), frames);
    } else {
        program->set_color_from_standard_lighting();
        auto* const off_unit = program->tex_unit(0);
        off_unit->set_tc_gen_base();
        file_path.assign(directory);
        file_path.append_component(identifier_prefix().c_str());
        file_path.append("off.png");
        off_unit->set_map(file_path);
        auto* const glow_unit = program->tex_unit(1);
        glow_unit->set_tc_gen_base();
        file_path.assign(directory);
        file_path.append_component(identifier_prefix().c_str());
        file_path.append("glow.png");
        glow_unit->set_map(file_path);
        if (tile_columns != grid_width || tile_rows != grid_height) {
            auto* const stage = off_unit->add_tc_mod_stage();
            stage->set_scale(static_cast<float>(grid_width) / static_cast<float>(tile_columns),
                             static_cast<float>(grid_height) / static_cast<float>(tile_rows));
        }
        auto* const glow_stage = glow_unit->add_tc_mod_stage();
        glow_stage->set_scale(static_cast<float>(grid_width), static_cast<float>(grid_height));
        auto* const animated_unit = program->tex_unit(2);
        animated_unit->set_tc_gen_base();
        auto const both_powers_of_two = std::has_single_bit(static_cast<std::uint32_t>(grid_height)) && std::has_single_bit(static_cast<std::uint32_t>(grid_width));
        animated_unit->texture_flags |= both_powers_of_two ? scene_texture_flags_power_of_two : scene_texture_flags;
        program->options |= animated_program_options;
        program->shader_core.assign("result = mul(color, tex0);\nemission = mul(tex1, tex2);\n");
        std::vector<engine::FilePath> frames;
        frames.reserve(steps.size());
        for (auto const& step : steps) {
            auto const extension = saver->extension();
            engine::format_text(step_name, "%s%zu%s", prefix.c_str(), static_cast<std::size_t>(step.unique_index), extension);
            file_path.assign(directory);
            file_path.append_component(step_name.c_str());
            frames.push_back(file_path);
        }
        animated_unit->set_animated_map(static_cast<float>(speed), frames);
    }
    file_path.assign(directory);
    file_path.append_component(identifier_prefix().c_str());
    file_path.append("mat.nl2mat");
    program->save(job, file_path);
    if (lamp_array_only) {
        SceneObjectData scene_object;
        scene_object.model_path.assign(lamp_array_path);
        scene_object.description.assign("Generated with ALTPaC");
        file_path.assign(directory);
        file_path.append_component(identifier_prefix().c_str());
        file_path.append("mat.nl2mat");
        scene_object.files["mat"].assign(file_path);
        file_path.assign(directory);
        file_path.append_component(identifier_prefix().c_str());
        file_path.append("sco.nl2sco");
        scene_object.save(job, file_path);
    }
}

namespace {
constexpr std::uint32_t MATERIAL_SHININESS = 0x4d;

constexpr float MINIMUM_EXTENT = 0.001f;

constexpr float MAXIMUM_EXTENT = 10.0f;

constexpr float MINIMUM_OFFSET = -10.0f;

constexpr float MAXIMUM_OFFSET = 10.0f;

constexpr std::int32_t MAXIMUM_TILE = 0x100;

constexpr std::array<engine::Vector2<float>, 4> SIDE_NORMAL_PLANAR = {{{.x = -1.0f, .y = 0.0f}, {.x = 0.0f, .y = -1.0f}, {.x = 1.0f, .y = 0.0f}, {.x = 0.0f, .y = 1.0f}}};

struct SideGeometry {
    std::array<engine::Vector3<float>, 4> corners;
    std::array<engine::Vector3<float>, 4> normals;
};

float clamped_extent(float value) {
    if (!(value > MINIMUM_EXTENT)) {
        return MINIMUM_EXTENT;
    }
    return value < MAXIMUM_EXTENT ? value : MAXIMUM_EXTENT;
}

float clamped_offset(float value) {
    if (!(value > MINIMUM_OFFSET)) {
        return MINIMUM_OFFSET;
    }
    return value < MAXIMUM_OFFSET ? value : MAXIMUM_OFFSET;
}

TrackTriggerPoint* find_trigger_point(CustomTrack* track, std::string const& name) {
    for (auto const& track_point : track->track_points) {
        auto* const trigger_point = track_point->as_track_trigger_point();
        if (trigger_point == nullptr) {
            continue;
        }
        auto const& trigger_name = trigger_point->trigger->name();
        if (trigger_name.empty()) {
            continue;
        }
        if (trigger_name == name) {
            return trigger_point;
        }
    }
    return nullptr;
}

double trigger_distance(CustomTrack* track, TrackTriggerPoint* trigger_point) {
    auto const coord = track->step_coord_from_vertex_span_position(trigger_point->vertex_span_position);
    return track->trace_distance(TrackTrace::center, coord);
}

void show_message(char const* text) {
    auto const buttons = engine::gui::MessageDialogFlag::ok | engine::gui::MessageDialogFlag::error_icon;
    engine::gui::MessageDialog::show_modal(application_name, text, &buttons);
}
}

void AltpacDialogImpl::add_entry(engine::StandardMesh* mesh, std::int32_t index, engine::RefObject* material, std::int32_t first, std::int32_t second,
                                   std::int32_t third) {
    mesh->set_node_entry(index, engine::StandardFace(first, second, third, material));
}

void AltpacDialogImpl::generate_scene_object(engine::JobState& job, engine::FilePath const& directory) {
    auto* const editor = editor_instance.get();
    if (editor == nullptr) {
        return;
    }
    auto* const coaster = editor->coaster.get();
    if (coaster == nullptr) {
        if (editor->park == nullptr) {
            show_message("Cannot generate scene object. No park is loaded.");
            return;
        }
        show_message("Cannot generate scene object. No coaster selected.");
        return;
    }
    auto const track_count = static_cast<std::uint32_t>(coaster->custom_tracks.size());
    if (track_count == 0) {
        show_message("Cannot generate scene object. Coaster has no custom tracks.");
        return;
    }
    auto* const window = this;
    std::string name;
    engine::FilePath file_path;
    auto default_material = engine::Material::create();
    default_material->set_name_text("default");
    default_material->color = 0xffccccccu;
    default_material->set_specular(0xffb2b2b2u, MATERIAL_SHININESS);
    auto altpac_material = engine::Material::create();
    altpac_material->set_name_text("altpac");
    altpac_material->color = 0xffffffffu;
    altpac_material->set_specular(0xffb2b2b2u, MATERIAL_SHININESS);
    {
        engine::FilePath texture("dummy.png");
        altpac_material->set_texture_moved(texture);
    }
    auto model = altpac_create_model();
    model->add_material(default_material.get(), true);
    model->add_material(altpac_material.get(), true);
    float height = 0.0f;
    window->get_view_float("scoheight.textfield", &height);
    height = clamped_extent(height);
    float width = 0.0f;
    window->get_view_float("scowidth.textfield", &width);
    width = clamped_extent(width);
    std::int32_t tile_value = 0;
    window->get_view_integer("scotile.textfield", &tile_value);
    auto const tile_limit = tile_value < MAXIMUM_TILE ? tile_value : MAXIMUM_TILE;
    auto const tile = tile_limit > 1 ? tile_limit : 1;
    float y_offset = 0.0f;
    window->get_view_float("scoyoffset.textfield", &y_offset);
    y_offset = clamped_offset(y_offset);
    float x_offset = 0.0f;
    window->get_view_float("scoxoffset.textfield", &x_offset);
    x_offset = clamped_offset(x_offset);
    auto top_flag = false;
    window->get_view_boolean("scotop.checkbox", &top_flag);
    auto bottom_flag = false;
    window->get_view_boolean("scobottom.checkbox", &bottom_flag);
    auto left_flag = false;
    window->get_view_boolean("scoleft.checkbox", &left_flag);
    auto right_flag = false;
    window->get_view_boolean("scoright.checkbox", &right_flag);
    std::string start_trigger;
    window->get_view_string("starttrigger.textfield", &start_trigger);
    engine::trim(start_trigger);
    std::string end_trigger;
    window->get_view_string("endtrigger.textfield", &end_trigger);
    engine::trim(end_trigger);
    bool start_found = false;
    bool end_found = false;
    bool has_segments = false;
    if (static_cast<std::int32_t>(track_count) >= 1) {
        auto const tile_float = static_cast<float>(tile);
        auto const grid_width_float = static_cast<float>(grid_width);
        auto const grid_height_float = static_cast<float>(grid_height);
        auto const aspect = grid_width_float / grid_height_float;
        auto const tiles_per_unit = tile_float / aspect;
        auto const height_scale = static_cast<double>(tiles_per_unit / height);
        auto const width_scale = static_cast<double>(tiles_per_unit / width);
        auto const width_double = static_cast<double>(width);
        auto const height_double = static_cast<double>(height);
        auto const x_offset_double = static_cast<double>(x_offset);
        auto const y_offset_double = static_cast<double>(y_offset);
        auto const left = static_cast<float>(width_double * -0.5 + x_offset_double);
        auto const top = static_cast<float>(height_double * 0.5 + y_offset_double);
        auto const bottom = static_cast<float>(height_double * -0.5 + y_offset_double);
        auto const right = static_cast<float>(width_double * 0.5 + x_offset_double);
        auto* const left_material = left_flag ? &altpac_material : &default_material;
        auto* const bottom_material = bottom_flag ? &altpac_material : &default_material;
        auto* const right_material = right_flag ? &altpac_material : &default_material;
        auto* const top_material = top_flag ? &altpac_material : &default_material;
        for (std::size_t index = 0; index != track_count; ++index) {
            ASSERT_VECTOR_INDEX(index, coaster->custom_tracks.size());
            auto* const track = coaster->custom_tracks[index].get();
            auto const track_length = track->trace_length(TrackTrace::center);
            double start_distance = 0.0;
            bool start_resolved = true;
            if (!start_trigger.empty()) {
                auto* const start_point = find_trigger_point(track, start_trigger);
                start_resolved = start_point != nullptr;
                if (start_point != nullptr) {
                    start_found = true;
                    start_distance = trigger_distance(track, start_point);
                }
            }
            double end_distance = track_length;
            bool end_resolved = true;
            if (!end_trigger.empty()) {
                auto* const end_point = find_trigger_point(track, end_trigger);
                end_resolved = end_point != nullptr;
                if (end_point != nullptr) {
                    end_found = true;
                    end_distance = trigger_distance(track, end_point);
                }
            }
            double range_start = 0.0;
            double range_length = 0.0;
            if (end_distance <= start_distance) {
                auto const closed_circuit = track->closed_circuit;
                auto const reversed_length = start_distance - end_distance;
                auto const wrapped_length = start_distance + (track_length - end_distance);
                range_start = closed_circuit == 0 ? end_distance : start_distance;
                range_length = closed_circuit == 0 ? reversed_length : wrapped_length;
            } else {
                range_start = start_distance;
                range_length = end_distance - start_distance;
            }
            auto const resolved = start_resolved && end_resolved;
            if (!(resolved && range_length >= 0.01)) {
                continue;
            }
            auto mesh = engine::create_standard_mesh();
            engine::format_text(name, "altpacobj%d", static_cast<std::int32_t>(index));
            mesh->set_name(name);
            model->add_mesh(mesh.get());
            static_cast<void>(model->create_mesh_node(mesh.get()));
            auto const segments = segment_count(SegmentRounding::nearest, range_length, 0.4f);
            if (segments < 0) {
                continue;
            }
            auto const boundaries = static_cast<std::int32_t>(static_cast<std::uint32_t>(segments) + 1u);
            std::int32_t previous_base = 0;
            for (std::int32_t boundary = 0;; ++boundary) {
                auto const offset = segment_boundary_position(boundary, segments, range_length, range_length, 0.0, range_length);
                auto position = range_start + offset;
                auto const wrap = position >= track_length && track->closed_circuit != 0 ? track_length : 0.0;
                position = position - wrap;
                auto const coord = track->step_coord_from_distance(TrackTrace::center, position, nullptr, nullptr);
                engine::Matrix4x3rm<float> frame;
                track->single_precision_frame_at(TrackTrace::center, true, &frame, coord);
                SideGeometry side;
                side.corners = {{{.x = left, .y = top, .z = 0.0f},
                                 {.x = left, .y = bottom, .z = 0.0f},
                                 {.x = right, .y = bottom, .z = 0.0f},
                                 {.x = right, .y = top, .z = 0.0f}}};
                for (std::size_t corner = 0; corner != side.corners.size(); ++corner) {
                    engine::Vector3<float> transformed;
                    engine::transform_point_matrix4x3rm_dispatched(frame, side.corners[corner], transformed);
                    side.corners[corner] = transformed;
                }
                for (std::size_t normal = 0; normal != side.normals.size(); ++normal) {
                    side.normals[normal] = frame.rotate_vector({.x = SIDE_NORMAL_PLANAR[normal].x, .y = SIDE_NORMAL_PLANAR[normal].y, .z = 0.0f});
                }
                auto const base = mesh->get_vertex_count();
                mesh->resize_vertices(base + 8, true);
                auto const length_coordinate = static_cast<float>(offset * height_scale);
                auto const width_coordinate = static_cast<float>(offset * width_scale);
                engine::Vertex vertex;
                vertex.position = side.corners[0];
                vertex.normal = side.normals[0];
                vertex.texture_coordinates[1] = {.x = 0.0f, .y = 0.0f};
                vertex.color = 0xff000000u;
                vertex.texture_coordinates[0] = {.x = length_coordinate, .y = tile_float};
                auto const set_vertex = [&](std::int32_t slot_index) {
                    mesh->set_vertex(static_cast<std::uint32_t>(slot_index), vertex);
                };
                set_vertex(base);
                vertex.position = side.corners[1];
                vertex.normal = side.normals[0];
                vertex.texture_coordinates[0] = {.x = length_coordinate, .y = 0.0f};
                set_vertex(base + 1);
                vertex.position = side.corners[1];
                vertex.normal = side.normals[1];
                vertex.texture_coordinates[0] = {.x = width_coordinate, .y = 0.0f};
                set_vertex(base + 2);
                vertex.position = side.corners[2];
                vertex.normal = side.normals[1];
                vertex.texture_coordinates[0] = {.x = width_coordinate, .y = tile_float};
                set_vertex(base + 3);
                vertex.position = side.corners[2];
                vertex.normal = side.normals[2];
                vertex.texture_coordinates[0] = {.x = length_coordinate, .y = 0.0f};
                set_vertex(base + 4);
                vertex.position = side.corners[3];
                vertex.normal = side.normals[2];
                vertex.texture_coordinates[0] = {.x = length_coordinate, .y = tile_float};
                set_vertex(base + 5);
                vertex.position = side.corners[3];
                vertex.normal = side.normals[3];
                vertex.texture_coordinates[0] = {.x = width_coordinate, .y = 0.0f};
                set_vertex(base + 6);
                vertex.position = side.corners[0];
                vertex.normal = side.normals[3];
                vertex.texture_coordinates[0] = {.x = width_coordinate, .y = tile_float};
                set_vertex(base + 7);
                if (boundary != 0) {
                    auto* const container = mesh->node_container();
                    auto const entry_base = container->face_count();
                    mesh->resize_node_entries(entry_base + 8, true);
                    auto* const left_object = left_material->get();
                    auto* const bottom_object = bottom_material->get();
                    auto* const right_object = right_material->get();
                    auto* const top_object = top_material->get();
                    add_entry(mesh.get(), entry_base, left_object, previous_base + 1, previous_base, base);
                    add_entry(mesh.get(), entry_base + 1, left_object, base, base + 1, previous_base + 1);
                    add_entry(mesh.get(), entry_base + 2, bottom_object, previous_base + 3, previous_base + 2, base + 2);
                    add_entry(mesh.get(), entry_base + 3, bottom_object, base + 2, base + 3, previous_base + 3);
                    add_entry(mesh.get(), entry_base + 4, right_object, previous_base + 5, previous_base + 4, base + 4);
                    add_entry(mesh.get(), entry_base + 5, right_object, base + 4, base + 5, previous_base + 5);
                    add_entry(mesh.get(), entry_base + 6, top_object, previous_base + 7, previous_base + 6, base + 6);
                    add_entry(mesh.get(), entry_base + 7, top_object, base + 6, base + 7, previous_base + 7);
                    has_segments = true;
                } else {
                    auto const cap_base = mesh->get_vertex_count();
                    mesh->resize_vertices(cap_base + 4, true);
                    vertex.normal = frame.rotate_vector({.x = 0.0f, .y = 0.0f, .z = 1.0f});
                    vertex.texture_coordinates[0] = {.x = 0.0f, .y = 0.0f};
                    vertex.position = side.corners[0];
                    set_vertex(cap_base);
                    vertex.position = side.corners[1];
                    set_vertex(cap_base + 1);
                    vertex.position = side.corners[2];
                    set_vertex(cap_base + 2);
                    vertex.position = side.corners[3];
                    set_vertex(cap_base + 3);
                    auto* const container = mesh->node_container();
                    auto const entry_base = container->face_count();
                    mesh->resize_node_entries(entry_base + 2, true);
                    add_entry(mesh.get(), entry_base, default_material.get(), cap_base, cap_base + 1, cap_base + 2);
                    add_entry(mesh.get(), entry_base + 1, default_material.get(), cap_base, cap_base + 2, cap_base + 3);
                }
                if (segments == boundary) {
                    auto const cap_base = mesh->get_vertex_count();
                    mesh->resize_vertices(cap_base + 4, true);
                    vertex.normal = frame.rotate_vector({.x = 0.0f, .y = 0.0f, .z = -1.0f});
                    vertex.texture_coordinates[0] = {.x = 0.0f, .y = 0.0f};
                    vertex.position = side.corners[0];
                    set_vertex(cap_base);
                    vertex.position = side.corners[1];
                    set_vertex(cap_base + 1);
                    vertex.position = side.corners[2];
                    set_vertex(cap_base + 2);
                    vertex.position = side.corners[3];
                    set_vertex(cap_base + 3);
                    auto* const container = mesh->node_container();
                    auto const entry_base = container->face_count();
                    mesh->resize_node_entries(entry_base + 2, true);
                    add_entry(mesh.get(), entry_base, default_material.get(), cap_base + 2, cap_base + 1, cap_base);
                    add_entry(mesh.get(), entry_base + 1, default_material.get(), cap_base + 3, cap_base + 2, cap_base);
                }
                previous_base = base;
                if (boundaries == boundary + 1) {
                    break;
                }
            }
        }
    }
    if (!start_trigger.empty() && !start_found) {
        engine::log_warning("Start trigger: No track trigger with name '%s' found\n", start_trigger.c_str());
    }
    if (!end_trigger.empty() && !end_found) {
        engine::log_warning("End trigger: No track trigger with name '%s' found\n", end_trigger.c_str());
    }
    SceneObjectData scene_object;
    file_path.assign(directory);
    file_path.append_component(identifier_prefix().c_str());
    file_path.append("obj.lwo");
    {
        engine::FilePath model_directory(file_path);
        model_directory.reduce_to_directory();
        bool placeholder_texture_used = false;
        auto exported = engine::export_lightwave_model(model.get(), model_directory, file_path, engine::LightWaveExportFlag{}, &placeholder_texture_used);
        if (exported.object != nullptr) {
            auto const file = engine::open_normal_file(file_path);
            if (file != nullptr) {
                bool verbose = false;
                engine::write_lightwave_object(&verbose, job, exported.object.get(), file.get());
            }
        }
        scene_object.model_path.assign(file_path);
        scene_object.description.assign("Generated with ALTPaC");
    }
    if (has_segments) {
        file_path.assign(directory);
        file_path.append_component(identifier_prefix().c_str());
        file_path.append("mat.nl2mat");
        scene_object.files["altpac"].assign(file_path);
    }
    file_path.assign(directory);
    file_path.append_component(identifier_prefix().c_str());
    file_path.append("sco.nl2sco");
    scene_object.save(job, file_path);
}
}
