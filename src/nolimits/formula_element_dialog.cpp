#include "nolimits/formula_element_dialog.hpp"

#include "engine/allege.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_message_dialog.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/gui/gui_font_cache.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "engine/system.hpp"
#include "nolimits/chosen_files.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/editor_element_commands.hpp"
#include "nolimits/editor_import_coaster.hpp"
#include "nolimits/formula_element_setup_dialog.hpp"
#include "nolimits/element_browser.hpp"
#include "nolimits/main.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/park.hpp"
#include "engine/file_path.hpp"

#include <cstdint>
#include <memory>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
constexpr auto DEFAULT_BUTTONS = engine::gui::MessageDialogFlag::yes_no_cancel | engine::gui::MessageDialogFlag::question_icon;
constexpr std::int32_t job_message_level = 10;
constexpr std::int32_t MINIMUM_ROLL_POINTS = 2;
constexpr std::int32_t MAXIMUM_ROLL_POINTS = 0x80;

}

FormulaElementDialog::FormulaElementDialog() {
    engine::FilePath const layout_path("base:data/gui/editor/experimental/formulaelementwindow.xml");
    load_path(layout_path, false);
    set_fires_update_events(true);
}

FormulaElementDialog::~FormulaElementDialog() = default;

void FormulaElementDialog::update_controls() {
    auto font = engine::gui::find_font(0, 1.0f, true, true, false, false);
    if (font.get() != nullptr) {
        auto text_field = find_text_field_view("formula.textfield");
        if (text_field.get() != nullptr) {
            text_field->set_font_object(font.get());
        }
    }
    if (model.editing != 0) {
        engine::Tools::intern_error("element already init'd");
    }
    auto* const editor = editor_instance.get();
    if (editor != nullptr) {
        auto* const park = editor->park.get();
        if (park != nullptr) {
            model.previous_recording = park->recording;
            park->recording = 1;
        }
        model.previous_tool_mode = editor->tool_mode;
        if (model.previous_tool_mode != EditorToolMode::element_editing) {
            editor->set_tool_mode(EditorToolMode::element_editing);
        }
    } else {
        model.previous_tool_mode = EditorToolMode::select_modify;
    }
    model.editing = 1;
    Dialog::update_controls();
    modified = 0;
    check_pending = true;
    checking_enabled = true;
    last_edit_milliseconds = static_cast<std::int32_t>(engine::System::milliseconds());
}

void FormulaElementDialog::check_formula(bool final_check) {
    if (!transfer_data(true, nullptr)) {
        return;
    }
    FormulaElementOptions options{.scale = 1.0, .mirror = false, .reverse = false, .full_orientation = false};
    std::string message;
    if (model.create_in_editor(editor_instance.get(), final_check, false, &options, &message)) {
        set_view_text("message.label", "Ready");
    } else {
        set_view_text_string("message.label", &message);
    }
}

void FormulaElementDialog::update(std::int32_t milliseconds) {
    if (!checking_enabled) {
        return;
    }
    if (!check_pending) {
        return;
    }
    if (static_cast<std::uint32_t>(milliseconds) - static_cast<std::uint32_t>(last_edit_milliseconds) < 0x5dd) {
        return;
    }
    check_pending = false;
    check_formula(true);
}

bool FormulaElementDialog::accepts_close_request(bool forced) {
    if (modified == 0) {
        return true;
    }
    auto const buttons = forced ? engine::gui::MessageDialogFlag::yes_no | engine::gui::MessageDialogFlag::question_icon : DEFAULT_BUTTONS;
    auto const answer = engine::gui::MessageDialog::show_modal("Formula Element", "Save changes of current element?", &buttons);
    if (answer == engine::gui::DialogResult::answered_yes) {
        save();
    }
    return answer != engine::gui::DialogResult::cancelled;
}

bool FormulaElementDialog::confirm_close(engine::gui::DialogResult reason) {
    auto const confirmed = Dialog::confirm_close(reason);
    if (!confirmed) {
        return confirmed;
    }
    checking_enabled = false;
    if (model.editing == 0) {
        engine::Tools::intern_error("element not init'd");
    }
    auto* const editor = editor_instance.get();
    model.undo_held_command(editor);
    if (editor != nullptr) {
        auto* const park = editor->park.get();
        if (park != nullptr) {
            park->recording = model.previous_recording;
        }
        editor->set_tool_mode(model.previous_tool_mode);
    }
    model.editing = 0;
    return confirmed;
}

void FormulaElementDialog::exchange_data(engine::gui::DataExchange* exchange) {
    exchange->string("formula.textfield", &model.formula, false);
    exchange->integer("rollpointcount.textfield", &model.roll_point_count);
    exchange->validate_integer_range_effect("rollpointcount.textfield", MINIMUM_ROLL_POINTS, MAXIMUM_ROLL_POINTS, false);
    exchange->set_label_text("message.label", "Ready");
    if (exchange->direction != engine::gui::DataExchangeDirection::to_controls) {
        return;
    }
    bool has_file = !file_path.text.empty();
    exchange->enabled("save.button", &has_file);
}

bool FormulaElementDialog::handle_pressed(engine::gui::GUIObject* source) {
    if (source->has_identifier("new.button")) {
        if (modified != 0) {
            auto const buttons = DEFAULT_BUTTONS;
            auto const answer = engine::gui::MessageDialog::show_modal("Formula Element", "Save changes of current element?", &buttons);
            if (answer == engine::gui::DialogResult::answered_yes) {
                save();
            } else if (answer == engine::gui::DialogResult::cancelled) {
                return true;
            }
        }
        model.clear();
        file_path.clear();
        transfer_data(false, nullptr);
        modified = 0;
        return true;
    }
    if (source->has_identifier("open.button")) {
        open_file();
        return true;
    }
    if (source->has_identifier("save.button")) {
        save();
        return true;
    }
    if (source->has_identifier("saveas.button")) {
        save_as();
        return true;
    }
    if (source->has_identifier("create.button")) {
        check_formula(false);
        fire_activated_event(1);
        return true;
    }
    if (source->has_identifier("setup.button")) {
        open_setup();
        return true;
    }
    if (source->has_identifier("gui.cancel")) {
        FormulaElementDialog::accepts_close_request(false);
    }
    return false;
}

void FormulaElementDialog::open_file() {
    if (modified != 0) {
        auto const buttons = DEFAULT_BUTTONS;
        auto const answer = engine::gui::MessageDialog::show_modal("Formula Element", "Save changes of current element?", &buttons);
        if (answer == engine::gui::DialogResult::answered_yes) {
            save();
        } else if (answer == engine::gui::DialogResult::cancelled) {
            return;
        }
    }
    ChosenFiles chosen;
    engine::gui::FileDialogFlag const flags{};
    auto const accepted = [&] {
        engine::FilePath directory;
        return choose_existing_files("Open Formula Element File", ".nl2formelem", "nolimits::browseformulaelementfile", &directory, "NoLimits 2 Formula-Element (*.nl2formelem)|*.nl2formelem||", &chosen.files, nullptr, &flags);
    }();
    if (!accepted) {
        return;
    }
    engine::JobState job;
    if (model.load(&job, chosen.files.data())) {
        file_path.assign(chosen.files.front());
    } else {
        file_path.clear();
        model.clear();
    }
    transfer_data(false, nullptr);
    modified = 0;
    engine::show_job_messages(&job, job_message_level);
}

void FormulaElementDialog::save() {
    if (file_path.text.empty()) {
        save_as();
        return;
    }
    if (!transfer_data(true, nullptr)) {
        return;
    }
    engine::JobState job;
    if (model.save_model(&job, &file_path)) {
        modified = 0;
    }
    engine::show_job_messages(&job, job_message_level);
}

void FormulaElementDialog::save_as() {
    if (!transfer_data(true, nullptr)) {
        return;
    }
    engine::FilePath chosen_path;
    auto loader = engine::IntrusivePointer<engine::RefObject>{new ElementPreviewLoader(false)};
    auto const accepted = [&] {
        engine::FilePath start;
        return choose_file("Save Formula Element File", ".nl2formelem", "nolimits::browseformulaelementfile", &start, "NoLimits 2 Formula-Element (*.nl2formelem)|*.nl2formelem||", &chosen_path, loader.get());
    }();
    if (!accepted) {
        return;
    }
    file_path.assign(chosen_path);
    engine::JobState job;
    if (model.save_model(&job, &file_path)) {
        modified = 0;
    }
    engine::show_job_messages(&job, job_message_level);
}

bool FormulaElementDialog::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    switch (static_cast<engine::gui::ViewEvent>(data->type)) {
    case engine::gui::ViewEvent::cursor_position_changed: {
        if (!source->has_identifier("formula.textfield")) {
            return false;
        }
        auto* const view = source->as_view();
        if (view == nullptr) {
            return true;
        }
        auto* const text_field =
            view->as_text_field_view();
        if (text_field == nullptr) {
            return true;
        }
        std::int32_t line = 0;
        std::int32_t column = 0;
        auto const found = text_field->caret_line_column(&line, &column, false);
        set_view_integer("line.textfield", found ? line + 1 : 0);
        return true;
    }
    case engine::gui::ViewEvent::string_value_changed:
        if (!source->has_identifier("formula.textfield")) {
            return false;
        }
        modified = 1;
        check_pending = true;
        last_edit_milliseconds = static_cast<std::int32_t>(engine::System::milliseconds());
        return true;
    case engine::gui::ViewEvent::integer_value_changed:
        if (!source->has_identifier("rollpointcount.textfield")) {
            return false;
        }
        modified = 1;
        check_formula(true);
        return true;
    default:
        return false;
    }
}

void FormulaElementDialog::open_setup() {
    engine::IntrusivePointer<FormulaElementSetupDialog> const setup{new FormulaElementSetupDialog()};
    setup->name = model.name;
    setup->preview = model.preview_image;
    setup->variables.clear();
    setup->questions.clear();
    model.fill_questions(&setup->variables, &setup->questions);
    if (setup->run_modal() == engine::gui::DialogResult::accepted) {
        model.name = setup->name;
        model.preview_image = setup->preview;
        auto& questions = model.variables;
        if (&questions != &setup->questions) {
            questions.assign(setup->questions.begin(), setup->questions.end());
        }
    }
}

void FormulaElementDialog::help_requested() {
    HelpBrowser::open_page("pages/formulaelement.html");
}
}
