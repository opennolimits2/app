#include "nolimits/nl2mat_deform_vertices_window.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_window.hpp"
#include "nolimits/main.hpp"
#include "nolimits/nl2_mat_tc_mod_window.hpp"
#include "nolimits/nl2mat_tex_unit_window.hpp"
#include "nolimits/nl2mat_wave_window.hpp"
#include "nolimits/help_browser.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>

namespace nolimits {
namespace {
constexpr std::size_t PARAMETER_SLOTS = 8;

constexpr std::size_t NAME_BUFFER_SIZE = 100;
}

NL2MATDeformVerticesWindow::NL2MATDeformVerticesWindow() {
    using engine::DeformVerticesType;
    using engine::WaveFunction;
    stage.reset();
    wave_function_choices.add_choice("Sine", WaveFunction::sine, true);
    wave_function_choices.add_choice("Cosine", WaveFunction::cosine, false);
    wave_function_choices.add_choice("Triangle", WaveFunction::triangle, false);
    wave_function_choices.add_choice("Square", WaveFunction::square, false);
    wave_function_choices.add_choice("Sawtooth", WaveFunction::sawtooth, false);
    wave_function_choices.add_choice("Inverse Sawtooth", WaveFunction::inverse_sawtooth, false);
    type_choices.add_choice("", DeformVerticesType::rotate, true);
    type_choices.add_choice("", DeformVerticesType::move, false);
    type_choices.add_choice("", DeformVerticesType::wave, false);
    type_choices.add_choice("", DeformVerticesType::autosprite, false);
    type_choices.add_choice("", DeformVerticesType::autosprite2, false);
    type_choices.add_choice("", DeformVerticesType::plant, false);
    engine::FilePath const layout_path("base:data/gui/editor/scenery/nl2matdeformverticeswindow.xml");
    load_path(layout_path, true);
}

void NL2MATDeformVerticesWindow::help_requested() {
    HelpBrowser::open_page("pages/nl2mateditor.html#deformverticestab");
}

void NL2MATDeformVerticesWindow::update_controls() {
    auto* const window = this;
    auto combo = window->find_combo_box_view("control0");
    if (combo.get() != nullptr) {
        combo->clear_items(false);
        for (auto const& choice : wave_function_choices.choices) {
            combo->add_item(choice.text.c_str(), false);
        }
        combo->refresh_items();
    }
    Dialog::update_controls();
    update_parameter_controls();
}

void NL2MATDeformVerticesWindow::update_parameter_controls() {
    auto* const window = this;
    std::array<std::string, PARAMETER_SLOTS> names;
    std::array<std::string, PARAMETER_SLOTS> units;
    std::int32_t index = -1;
    window->get_view_integer("mode.radiogroup", &index);
    stage.type = type_choices.value_at(index);
    switch (stage.type) {
    case engine::DeformVerticesType::wave:
        names[1].assign("Wave Base Height:");
        units[1].assign("m");
        names[2].assign("Wave Amplitude:");
        units[2].assign("m");
        names[3].assign("Wave Frequency:");
        units[3].assign("Hz");
        names[4].assign("Wave Phase:");
        units[4].assign("(0..1)");
        names[5].assign("Wave Size:");
        units[5].assign("m");
        break;
    case engine::DeformVerticesType::move:
        names[0].assign(" ");
        names[1].assign("Wave Base:");
        units[1].assign("m");
        names[2].assign("Wave Amplitude:");
        units[2].assign("m");
        names[3].assign("Wave Frequency:");
        units[3].assign("Hz");
        names[4].assign("Wave Phase:");
        units[4].assign("(0..1)");
        names[5].assign("DX:");
        units[5].assign("m");
        names[6].assign("DY:");
        units[6].assign("m");
        names[7].assign("DZ:");
        units[7].assign("m");
        break;
    case engine::DeformVerticesType::rotate:
        names[1].assign("Frequency:");
        units[1].assign("Hz");
        names[2].assign("Phase:");
        units[2].assign("(0..1)");
        names[3].assign("Axis X:");
        units[3].assign("m");
        names[4].assign("Axis Y:");
        units[4].assign("m");
        names[5].assign("Axis Z:");
        units[5].assign("m");
        break;
    case engine::DeformVerticesType::plant:
        names[1].assign("Frequency:");
        units[1].assign("Hz");
        names[2].assign("Strength:");
        units[2].assign("1");
        break;
    default:
        break;
    }
    std::array<char, NAME_BUFFER_SIZE> name;
    for (std::size_t slot = 0; slot < PARAMETER_SLOTS; ++slot) {
        auto const slot_number = static_cast<int>(slot);
        std::snprintf(name.data(), name.size(), "param%d.label", slot_number);
        if (slot != 0) {
            window->set_view_text_string(name.data(), &names[slot]);
        }
        auto const used = !names[slot].empty();
        window->set_view_visible(name.data(), used);
        std::snprintf(name.data(), name.size(), "control%d", slot_number);
        window->set_view_visible(name.data(), used);
        std::snprintf(name.data(), name.size(), "param%dunit.label", slot_number);
        window->set_view_text_string(name.data(), &units[slot]);
    }
}

bool NL2MATDeformVerticesWindow::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::combo_selection_changed)) {
        if (!source->has_identifier("control0")) {
            return false;
        }
        stage.wave_function = wave_function_choices.value_at(data->argument);
        return true;
    }
    if (data->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::integer_value_changed)) {
        return false;
    }
    if (!source->has_identifier("mode.radiogroup")) {
        return false;
    }
    update_parameter_controls();
    return true;
}

float* NL2MATDeformVerticesWindow::parameter_for_control(std::int32_t control) {
    auto& parameters = stage.parameters;
    auto const type = stage.type;
    switch (control) {
    case 1:
        if (type == engine::DeformVerticesType::wave || type == engine::DeformVerticesType::move) {
            return &parameters[3];
        }
        if (type == engine::DeformVerticesType::rotate) {
            return &parameters[5];
        }
        return type == engine::DeformVerticesType::plant ? &parameters[0] : nullptr;
    case 2:
        if (type == engine::DeformVerticesType::wave || type == engine::DeformVerticesType::move) {
            return &parameters[6];
        }
        if (type == engine::DeformVerticesType::rotate) {
            return &parameters[4];
        }
        return type == engine::DeformVerticesType::plant ? &parameters[1] : nullptr;
    case 3:
        if (type == engine::DeformVerticesType::wave || type == engine::DeformVerticesType::move) {
            return &parameters[5];
        }
        return type == engine::DeformVerticesType::rotate ? &parameters[0] : nullptr;
    case 4:
        if (type == engine::DeformVerticesType::wave || type == engine::DeformVerticesType::move) {
            return &parameters[4];
        }
        return type == engine::DeformVerticesType::rotate ? &parameters[1] : nullptr;
    case 5:
        if (type == engine::DeformVerticesType::wave || type == engine::DeformVerticesType::move) {
            return &parameters[0];
        }
        return type == engine::DeformVerticesType::rotate ? &parameters[2] : nullptr;
    case 6:
        return type == engine::DeformVerticesType::move ? &parameters[1] : nullptr;
    case 7:
        return type == engine::DeformVerticesType::move ? &parameters[2] : nullptr;
    default:
        return nullptr;
    }
}

void NL2MATDeformVerticesWindow::exchange_data(engine::gui::DataExchange* exchange) {
    using namespace engine::gui;
    auto* const window = this;
    constexpr std::int32_t LAST_CONTROL = 7;
    std::array<char, 16> name;
    if (exchange->direction == DataExchangeDirection::validate) {
        if (stage.type == engine::DeformVerticesType::wave) {
            validate_sign_effect(exchange, "control5", false);
        }
        return;
    }
    if (exchange->direction == DataExchangeDirection::from_controls) {
        for (std::int32_t control = 1; control <= LAST_CONTROL; ++control) {
            std::snprintf(name.data(), name.size(), "control%d", static_cast<int>(control));
            if (!exchange->targets_view(name.data())) {
                continue;
            }
            double value;
            exchange->double_value(name.data(), &value);
            auto* const parameter = parameter_for_control(control);
            if (parameter != nullptr) {
                *parameter = static_cast<float>(value);
            }
        }
        return;
    }
    if (exchange->direction != DataExchangeDirection::to_controls) {
        return;
    }
    if (exchange->targets_view("mode.radiogroup")) {
        window->set_view_integer("mode.radiogroup", type_choices.index_from_value(stage.type));
    }
    if (exchange->targets_view("control0")) {
        window->set_view_integer("control0", wave_function_choices.index_from_value(stage.wave_function));
    }
    for (std::int32_t control = 1; control <= LAST_CONTROL; ++control) {
        std::snprintf(name.data(), name.size(), "control%d", static_cast<int>(control));
        if (!exchange->targets_view(name.data())) {
            continue;
        }
        double value = 0.0;
        auto const* const parameter = parameter_for_control(control);
        if (parameter != nullptr) {
            value = static_cast<double>(*parameter);
        }
        exchange->double_value(name.data(), &value);
    }
}
}
