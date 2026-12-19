#include "nolimits/formula_element_setup_dialog.hpp"

#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/list_item.hpp"
#include "engine/gui/list_view.hpp"
#include "engine/job_state.hpp"
#include "engine/gui/bitmap_preview_loader.hpp"
#include "nolimits/chosen_files.hpp"
#include "nolimits/editor_import_coaster.hpp"
#include "nolimits/main.hpp"
#include "nolimits/multi_browser.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <new>
#include <utility>
#include <vector>

namespace nolimits {

namespace {

constexpr std::int32_t MAXIMUM_PREVIEW_WIDTH = 0x100;
constexpr std::int32_t MAXIMUM_PREVIEW_HEIGHT = 0xc0;
constexpr std::int32_t NO_SELECTION = -1;

}

FormulaElementSetupDialog::FormulaElementSetupDialog() : selected_question(NO_SELECTION) {
    engine::FilePath const layout_path("base:data/gui/editor/experimental/formulaelementsetupwindow.xml");
    load_path(layout_path, true);
}

FormulaElementSetupDialog::~FormulaElementSetupDialog() = default;

void FormulaElementSetupDialog::update_controls() {
    Dialog::update_controls();
    engine::gui::Window* const window = this;
    window->set_view_enabled("addquestion.button", false);
    window->set_view_enabled("removequestion.button", false);
    window->set_view_enabled("up.button", false);
    window->set_view_enabled("down.button", false);
    window->set_view_enabled("allowdecimal.checkbox", false);
    window->set_view_enabled("allowzero.checkbox", false);
    window->set_view_enabled("detaileddescription.textfield", false);
    window->set_view_enabled("briefdescription.textfield", false);
    window->set_view_enabled("minvalue.textfield", false);
    window->set_view_enabled("maxvalue.textfield", false);
    window->set_view_enabled("defaultvalue.textfield", false);
    window->set_view_enabled("unit.textfield", false);
    window->set_view_enabled("noneunit.radiobutton", false);
    window->set_view_enabled("meterunit.radiobutton", false);
    window->set_view_enabled("kmhunit.radiobutton", false);
    window->set_view_enabled("customunit.radiobutton", false);
}

bool FormulaElementSetupDialog::confirm_close(engine::gui::DialogResult reason) {
    if (reason == engine::gui::DialogResult::accepted && selected_question != NO_SELECTION) {
        store_selected_question();
    }
    return Dialog::confirm_close(reason);
}

void FormulaElementSetupDialog::store_selected_question() {
    auto const index = selected_question;
    if (index == NO_SELECTION) {
        return;
    }
    auto* const first_question = questions.data();
    engine::gui::set_focus_view(nullptr, engine::gui::FocusReason::pointer);
    engine::gui::Window* const window = this;
    auto* const question = first_question + static_cast<std::int64_t>(index);
    window->get_view_boolean("allowdecimal.checkbox", &question->allow_decimal);
    window->get_view_boolean("allowzero.checkbox", &question->allow_zero);
    window->get_view_string("unit.textfield", &question->unit_text);
    window->get_view_string("detaileddescription.textfield", &question->detailed_description);
    window->get_view_string("briefdescription.textfield", &question->brief_description);
    window->get_view_numeric("minvalue.textfield", &question->minimum);
    window->get_view_numeric("maxvalue.textfield", &question->maximum);
    window->get_view_numeric("defaultvalue.textfield", &question->default_value);
    auto unit = static_cast<std::int32_t>(question->unit_type);
    window->get_view_integer("unit.radiogroup", &unit);
    question->unit_type = static_cast<FormulaUnitType>(unit);
}

void FormulaElementSetupDialog::exchange_data(engine::gui::DataExchange* exchange) {
    exchange->string("name.textfield", &name, true);
    if (preview != nullptr) {
        exchange->image("preview.image", preview.get());
    }
    if (exchange->direction != engine::gui::DataExchangeDirection::to_controls) {
        return;
    }
    refresh_lists();
}

void FormulaElementSetupDialog::refresh_lists() {
    auto list = find_list_view("variables.list");
    if (list.get() != nullptr) {
        list->clear_items(false);
        for (auto const& variable : variables) {
            list->add_text_item(variable.name.c_str(), false);
        }
        list->layout();
    }
    list = find_list_view("questions.list");
    if (list.get() != nullptr) {
        selected_question = NO_SELECTION;
        list->clear_items(false);
        for (auto const& question : questions) {
            list->add_text_item(question.name.c_str(), false);
        }
        list->layout();
    }
}

bool FormulaElementSetupDialog::handle_pressed(engine::gui::GUIObject* source) {
    if (source->has_identifier("setpreview.button")) {
        choose_preview();
        return true;
    }
    if (source->has_identifier("addquestion.button")) {
        add_question();
        return true;
    }
    if (source->has_identifier("removequestion.button")) {
        remove_question();
        return true;
    }
    if (source->has_identifier("up.button")) {
        move_question_up();
        return true;
    }
    if (source->has_identifier("down.button")) {
        move_question_down();
        return true;
    }
    return false;
}

void FormulaElementSetupDialog::choose_preview() {
    engine::IntrusivePointer<engine::gui::BitmapPreviewLoader> loader{new engine::gui::BitmapPreviewLoader(true)};
    ChosenFiles chosen;
    engine::gui::FileDialogFlag const flags{};
    auto const accepted = [&] {
        engine::FilePath directory;
        return choose_existing_files("Select Preview Image", nullptr, "nolimits::browsepreviewimage", &directory, bitmap_file_filter(false), &chosen.files,
                                     loader.get(), &flags);
    }();
    if (!accepted || chosen.files.size() != 1) {
        return;
    }
    engine::JobState job;
    auto bitmap = engine::load_bitmap(job, chosen.files[0]);
    if (bitmap.get() == nullptr) {
        return;
    }
    if (preview == nullptr) {
        preview.reset(new engine::Bitmap());
    }
    auto* const target = preview.get();
    engine::BitmapSize const limited_size{.width = std::min(bitmap->size.width, MAXIMUM_PREVIEW_WIDTH),
                                        .height = std::min(bitmap->size.height, MAXIMUM_PREVIEW_HEIGHT)};
    target->set_size(limited_size);
    auto* const current = preview.get();
    engine::BitmapSize const target_size = current->size;
    bitmap->scale_into(target_size, true, true, current->pixels.get());
    transfer_data(false, "preview.image");
}

void FormulaElementSetupDialog::add_question() {
    auto list = find_list_view("variables.list");
    if (list.get() == nullptr) {
        return;
    }
    auto const index = list->selected_index();
    if (index == NO_SELECTION) {
        return;
    }
    store_selected_question();
    auto const position = variables.begin() + static_cast<std::int64_t>(index);
    questions.push_back(*position);
    variables.erase(variables.begin() + static_cast<std::int64_t>(index));
    refresh_lists();
}

void FormulaElementSetupDialog::remove_question() {
    auto list = find_list_view("questions.list");
    if (list.get() == nullptr) {
        return;
    }
    auto const index = list->selected_index();
    if (index == NO_SELECTION) {
        return;
    }
    store_selected_question();
    auto const position = questions.begin() + static_cast<std::int64_t>(index);
    variables.push_back(*position);
    questions.erase(questions.begin() + static_cast<std::int64_t>(index));
    refresh_lists();
}

void FormulaElementSetupDialog::move_question_up() {
    auto list = find_list_view("questions.list");
    if (list.get() == nullptr) {
        return;
    }
    auto const index = list->selected_index();
    auto const previous_index = index - 1;
    if (previous_index < 0) {
        return;
    }
    store_selected_question();
    auto const stored = questions[static_cast<std::uint32_t>(index)];
    questions[static_cast<std::uint32_t>(index)] = questions[static_cast<std::uint32_t>(previous_index)];
    questions[static_cast<std::uint32_t>(previous_index)] = stored;
    refresh_lists();
}

void FormulaElementSetupDialog::move_question_down() {
    auto list = find_list_view("questions.list");
    if (list.get() == nullptr) {
        return;
    }
    auto const index = list->selected_index();
    if (index == NO_SELECTION) {
        return;
    }
    auto const next_index = index + 1;
    if (next_index >= static_cast<std::int32_t>(list->items.size())) {
        return;
    }
    store_selected_question();
    auto const stored = questions[static_cast<std::int64_t>(index)];
    questions[static_cast<std::int64_t>(index)] = questions[static_cast<std::int64_t>(next_index)];
    questions[static_cast<std::int64_t>(next_index)] = stored;
    refresh_lists();
}

bool FormulaElementSetupDialog::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (data->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::selection_changed)) {
        return false;
    }
    engine::gui::Window* const window = this;
    auto const selection = data->argument;
    if (source->has_identifier("variables.list")) {
        window->set_view_enabled("addquestion.button", selection != NO_SELECTION);
        if (selection == NO_SELECTION) {
            return true;
        }
        auto list = find_list_view("questions.list");
        if (list.get() != nullptr) {
            list->set_selected_index(NO_SELECTION, true);
        }
        return true;
    }
    if (!source->has_identifier("questions.list")) {
        return false;
    }
    window->set_view_enabled("removequestion.button", selection != NO_SELECTION);
    window->set_view_enabled("up.button", selection > 0);
    auto down_enabled = false;
    if (selection >= 0) {
        auto const next = selection + 1;
        auto* const view = source->as_view();
        auto* const list_view = view->as_list_view();
        down_enabled = next < static_cast<std::int32_t>(list_view->items.size());
    }
    window->set_view_enabled("down.button", down_enabled);
    window->set_view_enabled("allowdecimal.checkbox", selection != NO_SELECTION);
    window->set_view_enabled("allowzero.checkbox", selection != NO_SELECTION);
    window->set_view_enabled("detaileddescription.textfield", selection != NO_SELECTION);
    window->set_view_enabled("briefdescription.textfield", selection != NO_SELECTION);
    window->set_view_enabled("minvalue.textfield", selection != NO_SELECTION);
    window->set_view_enabled("maxvalue.textfield", selection != NO_SELECTION);
    window->set_view_enabled("defaultvalue.textfield", selection != NO_SELECTION);
    window->set_view_enabled("unit.textfield", selection != NO_SELECTION);
    window->set_view_enabled("noneunit.radiobutton", selection != NO_SELECTION);
    window->set_view_enabled("meterunit.radiobutton", selection != NO_SELECTION);
    window->set_view_enabled("kmhunit.radiobutton", selection != NO_SELECTION);
    window->set_view_enabled("customunit.radiobutton", selection != NO_SELECTION);
    store_selected_question();
    selected_question = selection;
    if (selection == NO_SELECTION) {
        window->set_view_boolean("allowdecimal.checkbox", false);
        window->set_view_boolean("allowzero.checkbox", false);
        window->set_view_string("unit.textfield", "");
        window->set_view_string("detaileddescription.textfield", "");
        window->set_view_string("briefdescription.textfield", "");
        window->set_view_numeric("minvalue.textfield", 0.0);
        window->set_view_numeric("maxvalue.textfield", 0.0);
        window->set_view_numeric("defaultvalue.textfield", 0.0);
        window->set_view_boolean("noneunit.radiobutton", true);
        window->set_view_boolean("meterunit.radiobutton", false);
        window->set_view_boolean("kmhunit.radiobutton", false);
        window->set_view_boolean("customunit.radiobutton", false);
    } else {
        auto const& question = questions[static_cast<std::int64_t>(selection)];
        window->set_view_boolean("allowdecimal.checkbox", question.allow_decimal);
        window->set_view_boolean("allowzero.checkbox", question.allow_zero);
        window->set_view_string("unit.textfield", question.unit_text.c_str());
        window->set_view_string("detaileddescription.textfield", question.detailed_description.c_str());
        window->set_view_string("briefdescription.textfield", question.brief_description.c_str());
        window->set_view_numeric("minvalue.textfield", question.minimum);
        window->set_view_numeric("maxvalue.textfield", question.maximum);
        window->set_view_numeric("defaultvalue.textfield", question.default_value);
        window->set_view_integer("unit.radiogroup", static_cast<std::int32_t>(question.unit_type));
    }
    if (selection != NO_SELECTION) {
        auto list = find_list_view("variables.list");
        if (list.get() != nullptr) {
            list->set_selected_index(NO_SELECTION, true);
        }
    }
    return true;
}

}
