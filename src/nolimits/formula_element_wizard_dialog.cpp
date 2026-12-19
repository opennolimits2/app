#include "nolimits/formula_element_wizard_dialog.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/image_bitmap.hpp"
#include "engine/gui/image_view.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/text_format.hpp"
#include "nolimits/main.hpp"
#include "nolimits/unit_system_calls.hpp"
#include "nolimits/units.hpp"

#include <array>
#include <cfloat>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <new>
#include <string>
#include <vector>

namespace nolimits {

namespace {

constexpr std::size_t DESCRIPTION_LINE_COUNT = 4;
constexpr std::size_t DESCRIPTION_NAME_SIZE = 100;
constexpr std::int32_t INITIAL_INTEGER_MINIMUM = 0x08000000;
constexpr std::int32_t INITIAL_INTEGER_MAXIMUM = 0x07ffffff;
constexpr std::int32_t NO_STEP = -1;

std::int32_t rounded_to_integer(double value) {
    auto const bias = value < 0.0 ? -0x1.ffffffffffffcp-2 : 0.5;
    return static_cast<std::int32_t>(value + bias);
}

}

FormulaElementWizardDialog::FormulaElementWizardDialog(std::string const* dialog_title, engine::Bitmap* preview, std::vector<FormulaElementQuestion>* asked)
    : questions(asked), title(*dialog_title) {
    maximum = DBL_MAX;
    value = 0.0;
    minimum = -DBL_MAX;
    integer_value = 0;
    integer_minimum = INITIAL_INTEGER_MINIMUM;
    integer_maximum = INITIAL_INTEGER_MAXIMUM;
    current_step = NO_STEP;
    for (auto& question : *questions) {
        question.value = question.default_value;
    }
    {
        engine::FilePath const layout_path("base:data/gui/editor/experimental/formulaelementwizardwindow.xml");
        load_path(layout_path, true);
    }
    if (preview != nullptr) {
        auto view = find_image_view("preview.image");
        if (view.get() != nullptr) {
            auto image = engine::gui::make_image_bitmap(preview, true);
            view->set_image(image.get());
        }
    }
}

bool FormulaElementWizardDialog::show_step(std::int32_t step) {
    auto* const units = unit_system().get();
    if (current_step != NO_STEP) {
        if (!transfer_data(true, nullptr)) {
            return false;
        }
        auto& current = (*questions)[static_cast<std::int64_t>(current_step)];
        double entered = current.allow_decimal ? value : static_cast<double>(integer_value);
        if (current.unit_type == FormulaUnitType::speed) {
            entered = units::kmh(units->speed_from_unit(entered));
        } else if (current.unit_type == FormulaUnitType::length) {
            entered = units->length_from_unit(entered);
        }
        current.value = entered;
    }
    if (step < 0) {
        return true;
    }
    if (questions->size() <= static_cast<std::uint32_t>(step)) {
        return true;
    }
    std::string message;
    current_step = step;
    auto* const first_question = questions->data();
    auto text_field = find_text_field_view("value.textfield");
    if (text_field.get() != nullptr) {
        auto const& selected = first_question[static_cast<std::uint32_t>(step)];
        text_field->set_value_type(selected.allow_decimal ? engine::gui::TextFieldValueType::number : engine::gui::TextFieldValueType::integer);
    }
    auto& question = first_question[static_cast<std::uint32_t>(step)];
    set_description_lines(question.detailed_description.c_str());
    auto const next_step = static_cast<std::uint32_t>(step) + 1;
    engine::format_text(message, "%s: Step %d of %d", title.c_str(), static_cast<std::int32_t>(next_step), static_cast<std::int32_t>(questions->size()));
    set_title(message);
    message = question.brief_description;
    message.push_back(':');
    set_view_text_string("name.label", &message);
    auto const is_last = questions->size() == next_step;
    set_view_text("next.button", is_last ? "Finish" : "Next");
    set_view_enabled("back.button", step != 0);
    double shown_value;
    double shown_minimum;
    double shown_maximum;
    if (question.unit_type == FormulaUnitType::length) {
        set_view_text("unit.label", units->length_unit_name());
        shown_value = units->length_to_unit(question.value);
        shown_minimum = units->length_to_unit(question.minimum);
        shown_maximum = units->length_to_unit(question.maximum);
    } else if (question.unit_type == FormulaUnitType::speed) {
        set_view_text("unit.label", units->speed_unit_name());
        shown_value = units->speed_to_unit(units::speed(question.value));
        shown_minimum = units->speed_to_unit(units::speed(question.minimum));
        shown_maximum = units->speed_to_unit(units::speed(question.maximum));
    } else {
        if (question.unit_type == FormulaUnitType::custom_text) {
            set_view_text_string("unit.label", &question.unit_text);
        } else {
            set_view_text("unit.label", "");
        }
        shown_value = question.value;
        shown_minimum = question.minimum;
        shown_maximum = question.maximum;
    }
    if (question.allow_decimal) {
        value = shown_value;
        minimum = shown_minimum;
        maximum = shown_maximum;
        return true;
    }
    integer_value = rounded_to_integer(shown_value);
    integer_minimum = rounded_to_integer(shown_minimum);
    integer_maximum = rounded_to_integer(shown_maximum);
    return true;
}

void FormulaElementWizardDialog::set_description_lines(char const* text) {
    std::array<std::string, DESCRIPTION_LINE_COUNT> lines;
    std::size_t line = 0;
    for (char const* cursor = text;; ++cursor) {
        auto const character = *cursor;
        if (character == '\0') {
            break;
        }
        if (character == '\n') {
            if (line == DESCRIPTION_LINE_COUNT - 1) {
                break;
            }
            ++line;
            continue;
        }
        lines[line].push_back(character);
    }
    std::array<char, DESCRIPTION_NAME_SIZE> name;
    for (std::size_t index = 0; index != DESCRIPTION_LINE_COUNT; ++index) {
        std::snprintf(name.data(), name.size(), "description%d.label", static_cast<std::int32_t>(index + 1));
        set_view_text_string(name.data(), &lines[index]);
    }
}

void FormulaElementWizardDialog::update_controls() {
    show_step(0);
    Dialog::update_controls();
}

bool FormulaElementWizardDialog::handle_pressed(engine::gui::GUIObject* source) {
    if (source->has_identifier("next.button")) {
        auto const next = static_cast<std::int64_t>(current_step) + 1;
        auto const count = questions->size();
        if (count > static_cast<std::uint64_t>(next)) {
            if (show_step(static_cast<std::int32_t>(next))) {
                transfer_data(false, nullptr);
            }
        } else if (count == static_cast<std::uint64_t>(next)) {
            if (show_step(static_cast<std::int32_t>(next))) {
                request_close(engine::gui::DialogResult::accepted);
            }
        }
        return true;
    }
    if (!source->has_identifier("back.button")) {
        return false;
    }
    auto const previous = current_step - 1;
    if (previous >= 0 && show_step(previous)) {
        transfer_data(false, nullptr);
    }
    return true;
}

void FormulaElementWizardDialog::exchange_data(engine::gui::DataExchange* exchange) {
    if (current_step == NO_STEP) {
        return;
    }
    auto const& question = (*questions)[static_cast<std::int64_t>(current_step)];
    if (question.allow_decimal) {
        auto const field_minimum = minimum;
        auto const field_maximum = maximum;
        exchange->double_value("value.textfield", &value);
        exchange->validate_number_range_effect("value.textfield", field_minimum, field_maximum);
        if (!question.allow_zero) {
            exchange->validate_not_zero_effect("value.textfield");
        }
        return;
    }
    exchange->integer("value.textfield", &integer_value);
    exchange->validate_integer_range_effect("value.textfield", integer_minimum, integer_maximum, false);
    if (!question.allow_zero) {
        exchange->validate_integer_not_zero_effect("value.textfield");
    }
}

}
