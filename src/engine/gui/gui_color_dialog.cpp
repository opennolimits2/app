#include "engine/gui/gui_color_dialog.hpp"

#include "engine/allege.hpp"
#include "engine/bitmap.hpp"
#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/canvas_view.hpp"
#include "engine/gui/color_field_view.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_combo_box_view.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_pop_up_menu.hpp"
#include "engine/gui/gui_recent_data.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/label_view.hpp"
#include "engine/gui/pop_up_menu.hpp"
#include "engine/gui/ral_color_table.hpp"
#include "engine/gui/system_cursor.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/gui/tool_button_view.hpp"
#include "engine/job_state.hpp"
#include "engine/renderer.hpp"
#include "engine/scalar_math.hpp"
#include "engine/string_tools.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <string>

namespace engine::gui {

namespace {

constexpr std::int32_t MARKER_SIZE_IN_PIXELS = 3;

}

ColorDialog::ColorDialog(std::uint32_t initial_color) : color(initial_color) {
    JobState job;
    PackedColor{.channels = color}.hsb(&hsb);
    {
        engine::FilePath const path("base:data/gui/nl3d/colordialog.xml");
        load(job, path, true);
    }
    auto const previous = pick_button_locked;
    pick_button_locked = true;
    try {
        set_view_boolean("pick.button", true);
    } catch (...) {
        pick_button_locked = previous;
        throw;
    }
    pick_button_locked = previous;
    auto pick_button = find_tool_button_view("pick.button");
    if (pick_button.get() != nullptr) {
        engine::FilePath const dropper_path("base:data/cursors/dropper_16534216.png");
        auto dropper = load_bitmap(job, dropper_path);
        if (dropper.get() != nullptr) {
            pick_button->set_icon(dropper.get());
        }
    }
    set_input_filter(true);
}

void ColorDialog::release_pick_cursor() {
    picking = false;
    if (cursor_lock != 0) {
        if (cursor_lock_id() == cursor_lock) {
            set_cursor_lock(nullptr);
        }
    }
    cursor_lock = 0;
}

ColorDialog::~ColorDialog() {
    if (picking) {
        release_pick_cursor();
    }
}

void ColorDialog::stop_picking(bool apply) {
    if (!picking) {
        return;
    }
    release_pick_cursor();
    if (!apply) {
        return;
    }
    color = Renderer::instance()->pixel_color_under_cursor();
    PackedColor{.channels = color}.hsb(&hsb);
    refresh();
}

void ColorDialog::start_picking() {
    if (picking) {
        return;
    }
    auto const previous = pick_button_locked;
    pick_button_locked = true;
    try {
        set_view_boolean("pick.button", true);
    } catch (...) {
        pick_button_locked = previous;
        throw;
    }
    pick_button_locked = previous;
    picking = true;
    auto cursor = SystemCursor::for_type(SystemCursorType::crosshair);
    cursor_lock = set_cursor_lock(cursor.get());
    release_view_mouse_capture();
}

void ColorDialog::refresh() {
    transfer_data(false, nullptr);
    draw_hue_saturation();
    draw_brightness();
    update_ral_display();
}

void ColorDialog::remember_focused_view() {
    auto* const focused = focus_view();
    if (focused == nullptr || focused->containing_window() != this) {
        return;
    }
    recent_data().color_dialog_focused_identifier = focused->identifier;
}

void ColorDialog::focus_initial_view() {
    auto& identifier = recent_data().color_dialog_focused_identifier;
    if (identifier.empty()) {
        identifier = "hex.textfield";
    }
    auto view = find_view(identifier.c_str());
    if (view.get() == nullptr) {
        return;
    }
    set_focus_view(view.get(), FocusReason::pointer);
    if (identifier != "hex.textfield") {
        return;
    }
    if (auto* const field = view->as_text_field_view(); field != nullptr) {
        field->select_all();
    }
}

void ColorDialog::update_ral_display() {
    JobState job;
    auto const* const table = RalColorTable::instance(job);
    auto const* const ral_color = table == nullptr ? nullptr : table->find_by_color(color);
    if (ral_color == nullptr) {
        set_view_integer("ralcode.textfield", 0);
        set_view_text("ralcode.label", "<Unknown>");
        return;
    }
    set_view_integer("ralcode.textfield", ral_color->code);
    set_view_text_string("ralcode.label", &ral_color->name);
}

void ColorDialog::select_ral_code(std::int32_t code) {
    JobState job;
    auto const* const table = RalColorTable::instance(job);
    auto const* const ral_color = table == nullptr ? nullptr : table->find_by_code(code);
    if (ral_color == nullptr) {
        set_view_text("ralcode.label", "<Unknown>");
        return;
    }
    set_view_text_string("ralcode.label", &ral_color->name);
    color = ral_color->color;
    PackedColor{.channels = color}.hsb(&hsb);
    refresh();
}

void ColorDialog::edit_channel(char const* view_name, void (PackedColor::*set_channel)(std::uint8_t)) {
    std::int32_t value = 0;
    get_view_integer(view_name, &value);
    PackedColor edited = {.channels = color};
    (edited.*set_channel)(static_cast<std::uint8_t>(clamped(value, 0, 0xff)));
    if (edited.channels != color) {
        color = edited.channels;
        PackedColor{.channels = color}.hsb(&hsb);
    }
    refresh();
}

void ColorDialog::apply_hsb(HsbColor const& edited) {
    if (edited.hue != hsb.hue || edited.saturation != hsb.saturation || edited.brightness != hsb.brightness) {
        hsb = edited;
        hsb.apply_to(color);
    }
    refresh();
}

void ColorDialog::show_ral_menu() {
    JobState job;
    auto* const table = RalColorTable::instance(job);
    if (table == nullptr) {
        return;
    }
    auto menu = create_menu_item_menu();
    auto const label_height = create_label_view()->default_size.height;
    auto const rounded_height = round_to_integer(static_cast<float>(label_height - 2) * 0.85f);
    auto const icon_size = std::max(rounded_height - ((label_height - rounded_height) & 1), 1);
    IntrusivePointer<MenuItem> nearest;
    auto nearest_distance = static_cast<double>(std::numeric_limits<float>::max());
    auto previous_group = -1;
    auto first = true;
    for (auto const& ral_color : table->colors) {
        auto item = create_empty_menu_item();
        item->set_text(("RAL " + std::to_string(ral_color.code) + " - " + ral_color.name).c_str());
        auto icon = create_bitmap();
        icon->set_size({.width = icon_size, .height = icon_size});
        icon->fill(ral_color.color);
        item->icons.set_from_bitmap(icon.get(), icon_size, icon_size);
        item->action = [this, chosen = ral_color.color] {
            if (color != chosen) {
                color = chosen;
                PackedColor{.channels = color}.hsb(&hsb);
            }
            refresh();
        };
        if (color == ral_color.color) {
            nearest = item;
            nearest_distance = 0.0;
        } else if (nearest_distance != 0.0) {
            PackedColor const current = {.channels = color};
            PackedColor const candidate = {.channels = ral_color.color};
            auto distance = 0.0;
            for (std::size_t channel = 0; channel < 3; ++channel) {
                auto const difference = std::abs(current.channel(channel) - candidate.channel(channel));
                distance += std::pow(static_cast<double>(difference), 1.6);
            }
            if (distance < nearest_distance) {
                nearest = item;
                nearest_distance = distance;
            }
        }
        auto const group = ral_color.code / 1000;
        if (!first && group != previous_group) {
            menu->add_separator();
        }
        menu->add_item(item.get());
        first = false;
        previous_group = group;
    }
    if (nearest.get() != nullptr) {
        nearest->selected = true;
        nearest->checked = true;
    }
    PopUpMenu pop_up(menu.get(), nullptr, {.focused = true});
    pop_up.show(0, nullptr);
}

void ColorDialog::exchange_data(DataExchange* exchange) {
    if (exchange->direction == DataExchangeDirection::validate) {
        exchange->validate_integer_range_effect("red.textfield", 0, 0xff, true);
        exchange->validate_integer_range_effect("green.textfield", 0, 0xff, true);
        exchange->validate_integer_range_effect("blue.textfield", 0, 0xff, true);
        exchange->validate_integer_range_effect("hue.textfield", 0, 0x168, true);
        exchange->validate_integer_range_effect("saturation.textfield", 0, 0x64, true);
        exchange->validate_integer_range_effect("brightness.textfield", 0, 0x64, true);
    }
    if (exchange->direction != DataExchangeDirection::to_controls) {
        return;
    }
    auto hue_value = clamped(round_to_integer(hsb.hue), 0, 0x168);
    auto saturation_value = clamped(round_to_integer(hsb.saturation * 100.0f), 0, 0x64);
    auto brightness_value = clamped(round_to_integer(hsb.brightness * 100.0f), 0, 0x64);
    displayed_hue = hue_value;
    displayed_saturation = saturation_value;
    displayed_brightness = brightness_value;
    exchange->integer("hue.textfield", &hue_value);
    exchange->integer("saturation.textfield", &saturation_value);
    exchange->integer("brightness.textfield", &brightness_value);
    auto& recent = recent_data().colors;
    for (std::size_t index = 0; index < recent.size(); ++index) {
        char name[0xff];
        std::snprintf(name, sizeof(name), "recent%d.colorfield", static_cast<int>(index));
        exchange->color(name, &recent[index]);
    }
    exchange->color("color.colorfield", &color);
    auto red_value = static_cast<std::int32_t>(color & 0xff);
    auto green_value = static_cast<std::int32_t>((color >> 8) & 0xff);
    auto blue_value = static_cast<std::int32_t>((color >> 16) & 0xff);
    exchange->integer("red.textfield", &red_value);
    exchange->integer("green.textfield", &green_value);
    exchange->integer("blue.textfield", &blue_value);
    PackedColor const packed = {.channels = color};
    auto hex_text = packed.hex_text(false, packed.alpha() < 0xff);
    exchange->string("hex.textfield", &hex_text, true);
}

bool ColorDialog::handle_window_event(Window*, WindowEvent type, std::int32_t argument, Variant const*, Variant const* second) {
    if (type != WindowEvent::input || !picking) {
        return false;
    }
    if (static_cast<EventType>(argument) == EventType::mouse_move) {
        return true;
    }
    if (static_cast<EventType>(argument) != EventType::mouse_button) {
        return false;
    }
    ASSERT(std::holds_alternative<void const*>(*second));
    auto const* const input = static_cast<PointerInput const*>(std::get<void const*>(*second));
    if (input->pressed || input->button != MouseButton::left) {
        return false;
    }
    send_release_mouse_capture_event();
    auto apply = input->button == MouseButton::left;
    auto pick_button = find_view("pick.button");
    if (pick_button.get() != nullptr) {
        Point const origin = {};
        Point screen;
        auto const width = pick_button->rect.width;
        auto const height = pick_button->rect.height;
        pick_button->view_to_screen(&origin, &screen);
        auto const inside = !(screen.x > input->point.x) && !(screen.y > input->point.y) && screen.x + width > input->point.x &&
                            screen.y + height > input->point.y;
        if (inside) {
            apply = false;
        }
    }
    stop_picking(apply);
    return true;
}

bool ColorDialog::handle_object_event(GUIObject* source, ObjectEventData const* data) {
    auto const type = static_cast<ViewEvent>(data->type);
    if (type > ViewEvent::canvas_resized) {
        return false;
    }
    switch (type) {
    case ViewEvent::pressed: {
        if (source->has_identifier("gui.ok") || source->has_identifier("gui.cancel")) {
            remember_focused_view();
            return false;
        }
        if (starts_with(source->identifier.c_str(), "recent") && ends_with(source->identifier, ".colorfield")) {
            auto* const view = source->as_view();
            if (view == nullptr) {
                return false;
            }
            auto* const field = view->as_color_field_view();
            if (field == nullptr) {
                return false;
            }
            if (color != field->foreground_color) {
                color = field->foreground_color;
                PackedColor{.channels = color}.hsb(&hsb);
            }
            refresh();
            return true;
        }
        if (source->has_identifier("pick.button")) {
            if (pick_button_locked) {
                return false;
            }
            start_picking();
            return true;
        }
        if (source->has_identifier("ralcode.button")) {
            show_ral_menu();
            return true;
        }
        return false;
    }
    case ViewEvent::mouse_down: {
        if (source->has_identifier("colors1.canvas")) {
            if (data->argument != 1) {
                return true;
            }
            dragged_canvas = DraggedCanvas::hue_saturation;
            auto* const canvas = dynamic_cast<CanvasView*>(source);
            if (canvas == nullptr) {
                return true;
            }
            ASSERT(std::holds_alternative<std::int32_t>(data->first));

            ASSERT(std::holds_alternative<std::int32_t>(data->second));

            pick_hue_saturation(canvas, std::get<std::int32_t>(data->first), std::get<std::int32_t>(data->second));
            return true;
        }
        if (!source->has_identifier("colors2.canvas") || data->argument != 1) {
            return true;
        }
        dragged_canvas = DraggedCanvas::brightness;
        auto* const canvas = dynamic_cast<CanvasView*>(source);
        if (canvas == nullptr) {
            return true;
        }
        ASSERT(std::holds_alternative<std::int32_t>(data->first));

        ASSERT(std::holds_alternative<std::int32_t>(data->second));

        pick_brightness(canvas, std::get<std::int32_t>(data->first), std::get<std::int32_t>(data->second));
        return true;
    }
    case ViewEvent::mouse_up: {
        if (source->has_identifier("colors1.canvas")) {
            if (data->argument == 1) {
                dragged_canvas = DraggedCanvas::none;
            }
            return true;
        }
        if (source->has_identifier("colors2.canvas") && data->argument == 1) {
            dragged_canvas = DraggedCanvas::none;
        }
        return true;
    }
    case ViewEvent::mouse_moved: {
        if (source->has_identifier("colors1.canvas")) {
            if (dragged_canvas != DraggedCanvas::hue_saturation) {
                return true;
            }
            auto* const canvas = dynamic_cast<CanvasView*>(source);
            if (canvas == nullptr) {
                return true;
            }
            ASSERT(std::holds_alternative<std::int32_t>(data->first));

            pick_hue_saturation(canvas, data->argument, std::get<std::int32_t>(data->first));
            return true;
        }
        if (source->has_identifier("colors2.canvas") && dragged_canvas == DraggedCanvas::brightness) {
            auto* const canvas = dynamic_cast<CanvasView*>(source);
            if (canvas != nullptr) {
                ASSERT(std::holds_alternative<std::int32_t>(data->first));

                pick_brightness(canvas, data->argument, std::get<std::int32_t>(data->first));
            }
        }
        return true;
    }
    case ViewEvent::double_click: {
        auto const accepts = starts_with(source->identifier.c_str(), "recent") || source->has_identifier("colors1.canvas") ||
                             source->has_identifier("colors2.canvas");
        if (!accepts) {
            return false;
        }
        remember_focused_view();
        request_close(DialogResult::accepted);
        return true;
    }
    case ViewEvent::edit_committed: {
        if (source->has_identifier("red.textfield")) {
            edit_channel("red.textfield", &PackedColor::set_red);
            return true;
        }
        if (source->has_identifier("green.textfield")) {
            edit_channel("green.textfield", &PackedColor::set_green);
            return true;
        }
        if (source->has_identifier("blue.textfield")) {
            edit_channel("blue.textfield", &PackedColor::set_blue);
            return true;
        }
        if (source->has_identifier("hue.textfield")) {
            std::int32_t value = 0;
            get_view_integer("hue.textfield", &value);
            if (value == displayed_hue) {
                return true;
            }
            auto edited = hsb;
            edited.hue = static_cast<float>(clamped(value, 0, 0x168));
            apply_hsb(edited);
            return true;
        }
        if (source->has_identifier("saturation.textfield")) {
            std::int32_t value = 0;
            get_view_integer("saturation.textfield", &value);
            if (value == displayed_saturation) {
                return true;
            }
            auto const fraction = static_cast<float>(value) / 100.0f;
            auto edited = hsb;
            edited.saturation = fraction > 0.0f ? std::fmin(fraction, 1.0f) : 0.0f;
            apply_hsb(edited);
            return true;
        }
        if (source->has_identifier("brightness.textfield")) {
            std::int32_t value = 0;
            get_view_integer("brightness.textfield", &value);
            if (value == displayed_brightness) {
                return true;
            }
            auto const fraction = static_cast<float>(value) / 100.0f;
            auto edited = hsb;
            edited.brightness = fraction > 0.0f ? std::fmin(fraction, 1.0f) : 0.0f;
            apply_hsb(edited);
            return true;
        }
        if (source->has_identifier("hex.textfield")) {
            std::string text;
            auto const read = get_view_string("hex.textfield", &text);
            if (read) {
                color = PackedColor::from_hex_text(text, true);
                PackedColor{.channels = color}.hsb(&hsb);
                refresh();
            }
            return read;
        }
        if (source->has_identifier("ralcode.textfield")) {
            std::int32_t code = 0;
            if (!get_view_integer("ralcode.textfield", &code)) {
                return false;
            }
            select_ral_code(code);
            return true;
        }
        return false;
    }
    case ViewEvent::canvas_resized: {
        if (source->has_identifier("colors1.canvas")) {
            draw_hue_saturation();
            return true;
        }
        if (source->has_identifier("colors2.canvas")) {
            draw_brightness();
            return true;
        }
        return false;
    }
    default:
        return false;
    }
}

void ColorDialog::draw_hue_saturation() {
    auto canvas = find_canvas_view("colors1.canvas");
    if (canvas.get() == nullptr) {
        return;
    }
    auto graphics = canvas->create_graphics();
    if (graphics == nullptr) {
        return;
    }
    auto const width = canvas->rect.width;
    auto const height = canvas->rect.height;
    auto const last_column = width - 1;
    auto const last_row = height - 1;
    if (last_column >= 0 && last_row >= 0) {
        auto const column_span = static_cast<float>(last_column);
        auto const row_span = static_cast<float>(last_row);
        for (std::int32_t column = 0; column != width; ++column) {
            auto const hue = static_cast<float>(column) / column_span * 360.0f;
            auto row = last_row;
            for (std::int32_t step = 0; row != -1; ++step, --row) {
                auto const saturation = static_cast<float>(step) / row_span;
                PackedColor pixel;
                pixel.set_hsb(hue, saturation, hsb.brightness);
                graphics->set_pixel_color(column, row, pixel.channels);
            }
        }
    }
    auto const marker = scaled(MARKER_SIZE_IN_PIXELS);
    auto const marker_y = round_to_integer(hsb.saturation * static_cast<float>(last_row));
    auto const marker_x = round_to_integer(hsb.hue / 360.0f * static_cast<float>(last_column));
    auto const marker_extent = 1 + marker * 2;
    graphics->invert_frame(marker_x - marker, (last_row - marker) - marker_y, marker_extent, marker_extent);
    canvas->present_graphics(graphics, nullptr);
}

void ColorDialog::draw_brightness() {
    auto canvas = find_canvas_view("colors2.canvas");
    if (canvas.get() == nullptr) {
        return;
    }
    auto graphics = canvas->create_graphics();
    if (graphics == nullptr) {
        return;
    }
    auto const width = canvas->rect.width;
    auto const height = canvas->rect.height;
    auto const last_row = height - 1;
    if (last_row >= 0) {
        auto const row_span = static_cast<float>(last_row);
        if (width > 0) {
            for (std::int32_t step = 0; step != height; ++step) {
                auto const brightness = static_cast<float>(step) / row_span;
                PackedColor pixel;
                pixel.set_hsb(hsb.hue, hsb.saturation, brightness);
                for (std::int32_t column = 0; column != width; ++column) {
                    graphics->set_pixel_color(column, last_row - step, pixel.channels);
                }
            }
        }
    }
    auto const marker = scaled(MARKER_SIZE_IN_PIXELS);
    auto const marker_y = round_to_integer(hsb.brightness * static_cast<float>(last_row));
    graphics->invert_frame(0, (last_row - marker) - marker_y, width, 1 + marker * 2);
    canvas->present_graphics(graphics, nullptr);
}

void ColorDialog::pick_hue_saturation(CanvasView* canvas, std::int32_t x, std::int32_t y) {
    auto const last_column = canvas->rect.width - 1;
    auto const column = x > 0 ? (x < last_column ? x : last_column) : 0;
    auto const height = canvas->rect.height;
    auto const last_row = height - 1;
    auto const row = y < last_row ? y : last_row;
    auto const hue_fraction = static_cast<float>(column) / static_cast<float>(last_column) * 360.0f;
    hsb.hue = hue_fraction > 0.0f ? std::fmin(hue_fraction, 360.0f) : 0.0f;
    auto const from_bottom = (y <= 0 ? -1 : ~row) + height;
    auto const saturation_fraction = static_cast<float>(from_bottom) / static_cast<float>(last_row);
    hsb.saturation = saturation_fraction > 0.0f ? std::fmin(saturation_fraction, 1.0f) : 0.0f;
    hsb.apply_to(color);
    refresh();
}

void ColorDialog::pick_brightness(CanvasView* canvas, std::int32_t, std::int32_t y) {
    auto const height = canvas->rect.height;
    auto const last_row = height - 1;
    auto const row = y < last_row ? y : last_row;
    auto const from_bottom = (y <= 0 ? -1 : ~row) + height;
    auto const brightness_fraction = static_cast<float>(from_bottom) / static_cast<float>(last_row);
    hsb.brightness = brightness_fraction > 0.0f ? std::fmin(brightness_fraction, 1.0f) : 0.0f;
    hsb.apply_to(color);
    refresh();
}

void ColorDialog::update_controls() {
    Dialog::update_controls();
    auto field = find_color_field_view("color.colorfield");
    if (field.get() != nullptr) {
        field->picks_color = false;
        field->set_shows_tooltip_from_color(true);
    }
}

bool ColorDialog::confirm_close(DialogResult reason) {
    if (picking) {
        release_pick_cursor();
    }
    auto const confirmed = Dialog::confirm_close(reason);
    if (reason == DialogResult::accepted && confirmed) {
        auto& recent = recent_data().colors;
        if (color != recent[0]) {
            auto const known = std::find(recent.begin() + 1, recent.end(), color) != recent.end();
            if (!known) {
                std::copy_backward(recent.begin(), recent.end() - 1, recent.end());
                recent[0] = color;
            }
        }
    }
    return confirmed;
}

bool ColorDialog::choose_color(std::uint32_t* color) {
    IntrusivePointer<ColorDialog> const dialog{new ColorDialog(*color)};
    auto const accepted = dialog->run_modal() == DialogResult::accepted;
    if (accepted) {
        *color = dialog->color;
    }
    return accepted;
}

}
