#include "nolimits/individual_car_setup_dialog.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_window.hpp"
#include "nolimits/coaster_properties_dialog.hpp"
#include "nolimits/main.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/texture_browser.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace nolimits {

namespace {

constexpr std::int32_t LAST_TEXTURE_NUMBER = 6;

}

IndividualCarSetupDialog::IndividualCarSetupDialog(std::int32_t new_option_count)
    : option_count(new_option_count),
      color_entries{{
          {.field = "car.colorfield",
           .check_box = "indcarcolor.checkbox",
           .color = &setup.colors.car,
           .inherited_color = &inherited_setup.colors.car,
           .part = StyleColors::CAR},
          {.field = "seat.colorfield",
           .check_box = "indseatcolor.checkbox",
           .color = &setup.colors.seat,
           .inherited_color = &inherited_setup.colors.seat,
           .part = StyleColors::SEAT},
          {.field = "bogie.colorfield",
           .check_box = "indbogiecolor.checkbox",
           .color = &setup.colors.bogie,
           .inherited_color = &inherited_setup.colors.bogie,
           .part = StyleColors::BOGIE},
          {.field = "harness.colorfield",
           .check_box = "indharnesscolor.checkbox",
           .color = &setup.colors.harness,
           .inherited_color = &inherited_setup.colors.harness,
           .part = StyleColors::HARNESS},
          {.field = "chassis.colorfield",
           .check_box = "indchassiscolor.checkbox",
           .color = &setup.colors.chassis,
           .inherited_color = &inherited_setup.colors.chassis,
           .part = StyleColors::CHASSIS},
          {.field = "accent.colorfield",
           .check_box = "indaccentcolor.checkbox",
           .color = &setup.colors.accent,
           .inherited_color = &inherited_setup.colors.accent,
           .part = StyleColors::ACCENT},
          {.field = "accent2.colorfield",
           .check_box = "indaccent2color.checkbox",
           .color = &setup.colors.second_accent,
           .inherited_color = &inherited_setup.colors.second_accent,
           .part = StyleColors::SECOND_ACCENT},
          {.field = "wheel.colorfield",
           .check_box = "indwheelcolor.checkbox",
           .color = &setup.colors.wheel,
           .inherited_color = &inherited_setup.colors.wheel,
           .part = StyleColors::WHEEL},
          {.field = "wheel2.colorfield",
           .check_box = "indwheel2color.checkbox",
           .color = &setup.colors.second_wheel,
           .inherited_color = &inherited_setup.colors.second_wheel,
           .part = StyleColors::SECOND_WHEEL},
          {.field = "floor.colorfield",
           .check_box = "indfloorcolor.checkbox",
           .color = &setup.colors.floor,
           .inherited_color = &inherited_setup.colors.floor,
           .part = StyleColors::FLOOR},
      }} {
    engine::FilePath const layout_path("base:data/gui/editor/coaster/carsetup.xml");
    load_path(layout_path, true);
}

void IndividualCarSetupDialog::update_controls() {
    engine::gui::Window* const window = this;
    if (option_count <= 5) {
        for (auto number = option_count + 1; number != LAST_TEXTURE_NUMBER + 1; ++number) {
            std::array<char, 0x100> name;
            std::snprintf(name.data(), name.size(), "cartexture%d.label", number);
            window->set_view_visible(name.data(), false);
            std::snprintf(name.data(), name.size(), "cartexture%d.textfield", number);
            window->set_view_visible(name.data(), false);
            std::snprintf(name.data(), name.size(), "browsecartexture%d.button", number);
            window->set_view_visible(name.data(), false);
        }
    }
    for (auto const& entry : setup.entries) {
        if (entry.value > 5) {
            continue;
        }
        texture_paths[entry.value].assign(entry.path);
    }
    struct OptionalColor {
        char const* field;
        char const* check_box;
        std::string const* title;
    };
    auto const optional_colors = std::to_array<OptionalColor>({
        {.field = "accent.colorfield", .check_box = "indaccentcolor.checkbox", .title = &accent_color_title},
        {.field = "accent2.colorfield", .check_box = "indaccent2color.checkbox", .title = &second_accent_color_title},
        {.field = "wheel.colorfield", .check_box = "indwheelcolor.checkbox", .title = &wheel_color_title},
        {.field = "wheel2.colorfield", .check_box = "indwheel2color.checkbox", .title = &second_wheel_color_title},
        {.field = "floor.colorfield", .check_box = "indfloorcolor.checkbox", .title = &floor_color_title},
    });
    for (auto const& color : optional_colors) {
        window->set_view_visible(color.field, !color.title->empty());
        window->set_view_visible(color.check_box, !color.title->empty());
    }
    for (auto const& color : optional_colors) {
        if (!color.title->empty()) {
            window->set_view_text_string(color.check_box, color.title);
        }
    }
    Dialog::update_controls();
}

bool IndividualCarSetupDialog::confirm_close(engine::gui::DialogResult reason) {
    auto const confirmed = Dialog::confirm_close(reason);
    if (!confirmed) {
        return confirmed;
    }
    setup.entries.clear();
    for (std::int32_t index = 0; index < option_count; ++index) {
        auto const& path = texture_paths[static_cast<std::size_t>(index)];
        if (path.text.empty()) {
            continue;
        }
        setup.entries.emplace_back(path, static_cast<std::uint32_t>(index));
    }
    return confirmed;
}

void IndividualCarSetupDialog::exchange_data(engine::gui::DataExchange* exchange) {
    auto& enabled_colors = setup.colors.enabled_colors;
    for (auto const& entry : color_entries) {
        auto const was_updating = updating;
        updating = true;
        bool const original = (enabled_colors & entry.part) != 0;
        bool value = original;
        exchange->check_box(entry.check_box, &value);
        if (value != original) {
            enabled_colors = (enabled_colors & ~entry.part) | (value ? entry.part : 0u);
        }
        exchange->color(entry.field, &entry.color->channels);
        updating = was_updating;
    }
    for (std::int64_t number = 1; number - 1 < option_count; ++number) {
        std::array<char, 0x100> name;
        std::snprintf(name.data(), name.size(), "cartexture%d.textfield", static_cast<std::int32_t>(number));
        auto const base = park_file_path();
        auto const flags_for_path = engine::gui::PathFieldFlag::validated;
        exchange->path(name.data(), base, &texture_paths[static_cast<std::size_t>(number - 1)], flags_for_path);
    }
}

bool IndividualCarSetupDialog::handle_pressed(engine::gui::GUIObject* source) {
    for (std::int32_t number = 1; number <= LAST_TEXTURE_NUMBER; ++number) {
        std::array<char, 0x64> name;
        std::snprintf(name.data(), name.size(), "browsecartexture%d.button", number);
        if (source->has_identifier(name.data())) {
            browse_texture(number - 1);
            return true;
        }
    }
    return false;
}

void IndividualCarSetupDialog::browse_texture(std::int32_t index) {
    engine::FilePath current;
    std::vector<engine::FilePath> chosen;
    MultiBrowserDialog* browser = nullptr;
    {
        auto const base = park_file_path();
        browser = open_texture_browser("Park Base", &base, true, true, false, false);
    }
    std::array<char, 0x100> name;
    std::snprintf(name.data(), name.size(), "cartexture%d.textfield", index + 1);
    {
        auto const base = park_file_path();
        get_view_path(name.data(), base, &current);
    }
    if (!current.text.empty()) {
        chosen.push_back(current);
    }
    auto const answer = browser->run(&chosen, false);
    if (answer != engine::gui::DialogResult::accepted || chosen.empty()) {
        return;
    }
    auto const base = park_file_path();
    set_view_path(name.data(), base, chosen.front(), false, false);
}

bool IndividualCarSetupDialog::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* event) {
    engine::gui::Window* const window = this;
    if (event->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::foreground_color_changed)) {
        for (auto const& entry : color_entries) {
            if (!source->has_identifier(entry.field)) {
                continue;
            }
            if (!updating) {
                updating = true;
                window->set_view_boolean(entry.check_box, true);
                updating = false;
            }
            return true;
        }
        return false;
    }
    if (event->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::boolean_value_changed)) {
        for (auto const& entry : color_entries) {
            if (!source->has_identifier(entry.check_box)) {
                continue;
            }
            if (!updating && event->argument == 0) {
                updating = true;
                window->set_view_color(entry.field, entry.inherited_color->channels);
                updating = false;
            }
            return true;
        }
    }
    return false;
}

}
