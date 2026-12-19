#include "nolimits/environment_background_layer_dialog.hpp"

#include "engine/allege.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/text_field_view.hpp"
#include "nolimits/main.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/texture_browser.hpp"
#include "nolimits/unit_system_calls.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <new>
#include <string>
#include <vector>

namespace nolimits {
namespace {
constexpr std::size_t PERCENTAGE_TEXT_SIZE = 100;
constexpr std::int32_t MAXIMUM_PERCENTAGE = 100;
constexpr std::int32_t MINIMUM_PERCENTAGE = 0;
constexpr double MAXIMUM_TEXTURE_REPEATS = 4096.0;
constexpr double MAXIMUM_SLOPE = 90.0;

}

bool EnvironmentBackgroundLayerDialog::percentage_label(engine::gui::ObjectEventData const* data, char const* label) {
    auto const value = static_cast<std::int32_t>(engine::gui::object_event_number(data) * 100.0);
    auto const limited = value < MAXIMUM_PERCENTAGE ? value : MAXIMUM_PERCENTAGE;
    auto const clamped = limited > MINIMUM_PERCENTAGE ? limited : MINIMUM_PERCENTAGE;
    std::array<char, PERCENTAGE_TEXT_SIZE> text;
    std::snprintf(text.data(), text.size(), "%d%%", clamped);
    set_view_text(label, text.data());
    return true;
}

EnvironmentBackgroundLayerDialog::EnvironmentBackgroundLayerDialog(char const* category_text, engine::FilePath const& base_path) : base(base_path) {
    if (category_text != nullptr) {
        category.assign(category_text);
    }
    engine::FilePath const layout_path("base:data/gui/editor/environment/environmentbolayerwindow.xml");
    load_path(layout_path, true);
    if (auto const repeats = find_text_field_view("texturerepeats.textfield"); repeats.get() != nullptr) {
        repeats->set_number_range(1.0, MAXIMUM_TEXTURE_REPEATS);
    }
    for (auto const* const name : {"minslope.textfield", "maxslope.textfield"}) {
        if (auto const slope = find_text_field_view(name); slope.get() != nullptr) {
            slope->set_number_range(0.0, MAXIMUM_SLOPE);
        }
    }
}

void EnvironmentBackgroundLayerDialog::exchange_data(engine::gui::DataExchange* exchange) {
    exchange->float_value("coverage.slider", &layer.coverage);
    exchange->float_value("noise.slider", &layer.noise);
    exchange->float_value("noisedetail.slider", &layer.noise_detail);
    std::array const slope_fields = {"minslope.textfield", "minslopeinner.textfield", "maxslopeinner.textfield", "maxslope.textfield"};
    for (std::size_t index = 0; index != slope_fields.size(); ++index) {
        exchange->float_value(slope_fields[index], &layer.slope_trapezoid.points[index]);
        exchange->validate_number_range_effect(slope_fields[index], 0.0, MAXIMUM_SLOPE);
    }
    TrapezoidRange::validate_effect(exchange, slope_fields);
    if (!base.text.empty()) {
        auto const texture_flags = engine::gui::PathFieldFlag::validated | engine::gui::PathFieldFlag::forbids_blank;
        exchange->path("texture.textfield", base, &layer.texture, texture_flags);
        auto const plant_mask_flags = engine::gui::PathFieldFlag::validated;
        exchange->path("plantmask.textfield", base, &layer.plant_mask, plant_mask_flags);
    } else {
        exchange->path("texture.textfield", &layer.texture);
        exchange->path("plantmask.textfield", &layer.plant_mask);
    }
    exchange->float_value("texturerepeats.textfield", &layer.repeats);
    for (auto const* const label : {"minheightunit.label", "minheightinnerunit.label", "maxheightinnerunit.label", "maxheightunit.label"}) {
        exchange->set_label_text(label, unit_system().get()->length_unit_name());
    }
    std::array const height_fields = {"minheight.textfield", "minheightinner.textfield", "maxheightinner.textfield", "maxheight.textfield"};
    for (std::size_t index = 0; index != height_fields.size(); ++index) {
        exchange->converted_float(height_fields[index], &layer.height_trapezoid.points[index], unit_system().get()->distance_converter());
    }
    TrapezoidRange::validate_effect(exchange, height_fields);
}

bool EnvironmentBackgroundLayerDialog::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::numeric_value_changed)) {
        if (source->has_identifier("coverage.slider")) {
            return percentage_label(data, "coverage.label");
        }
        if (source->has_identifier("noise.slider")) {
            return percentage_label(data, "noise.label");
        }
        if (source->has_identifier("noisedetail.slider")) {
            return percentage_label(data, "noisedetail.label");
        }
        return false;
    }
    if (data->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::pressed)) {
        return false;
    }
    if (source->has_identifier("texturebrowse.button")) {
        browse_texture("texture.textfield");
        return true;
    }
    if (source->has_identifier("plantmaskbrowse.button")) {
        browse_texture("plantmask.textfield");
        return true;
    }
    return false;
}

void EnvironmentBackgroundLayerDialog::browse_texture(char const* name) {
    std::string text;
    engine::FilePath current;
    std::vector<engine::FilePath> chosen;
    auto* const browser = open_texture_browser(category.c_str(), &base, true, false, false, false);
    if (!base.text.empty()) {
        get_view_path(name, base, &current);
    } else {
        get_view_string(name, &text);
        current.set_text(text.c_str());
    }
    if (!current.text.empty()) {
        chosen.push_back(current);
    }
    if (browser->run(&chosen, false) != engine::gui::DialogResult::accepted || chosen.empty()) {
        return;
    }
    if (!base.text.empty()) {
        set_view_path(name, base, chosen.front(), false, false);
        return;
    }
    chosen.front().get_text(text);
    set_view_string(name, text.c_str());
}
}
