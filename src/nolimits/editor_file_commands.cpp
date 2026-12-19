#include "nolimits/editor_commands.hpp"

#include "engine/csv_helper.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_message_dialog.hpp"
#include "engine/gui/gui_modal.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "nolimits/coaster.hpp"

#include "nolimits/input_block_scope.hpp"
#include "nolimits/editor_views.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/internal_error_text.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/version.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/editor_base_new_dialog.hpp"
#include "nolimits/editor_new_dialog.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_browser.hpp"
#include "nolimits/park_creation.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/play_frame.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {

namespace {

constexpr std::int32_t job_message_level = 10;
constexpr std::uint8_t recent_parks_mode = 0;
constexpr char NEW_PARK_NAME[] = "newpark";
constexpr std::int32_t NO_COASTER_INDEX = -1;

}

void Editor::file_new() {
    engine::JobState job;
    if (confirm_close(&job)) {
        if (!default_browser_directory_writable) {
            std::string message;
            message.append("This software requires write access to the user's Documents folder.\n");
            message.append("\n");
            message.append("New park files, screenshots, and other new files created by the user are stored there.\n");
            message.append("\n");
            message.append("Please allow this app to access the documents folder in System Preferences and restart this app...\n");
            message.append("\n");
            message.append("In System Preferences...\n");
            message.append("-> Privacy & Security\n");
            message.append("-> Files and Folders\n");
            message.append("-> Please allow '");
            message.append(application_name);
            message.append("' to access the Documents folder.\n");
            auto const buttons = engine::gui::MessageDialogFlag::ok | engine::gui::MessageDialogFlag::warning_icon;
            engine::gui::MessageDialog::show_modal("Cannot save files", message.c_str(), &buttons);
        }
        engine::FilePath path;
        engine::IntrusivePointer<EditorNewDialog> const dialog(new EditorNewDialog());
        dialog->park_name.assign(NEW_PARK_NAME);
        dialog->park_path.assign(default_browser_directory());
        if (dialog->run_modal() == engine::gui::DialogResult::accepted) {
            InputBlockScope const input_block;
            WaitCursorScope const wait_cursor(engine::gui::is_initialized());
            engine::set_job_status(job, "New", engine::JobStatusStyle::plain);
            dialog->park_file_path(&path);
            if (create_new_park(job, path)) {
                std::uint8_t const mode = recent_parks_mode;
                obtain_park_browser(&mode)->add_recent_path(path);
            }
            job.close_progress();
        }
    }
    engine::show_job_messages(&job, job_message_level);
    obtain_views()->refresh_views();
    refresh_menu_pending = true;
    redraw_pending = 1;
    refresh_panels();
}

void Editor::file_end() {
    if (engine::nested_event_loop_depth > 0) {
        return;
    }
    set_cursor_hidden(false);
    engine::JobState job;
    if (auto* const park = this->park.get(); park != nullptr) {
        auto* const coaster = this->coaster.get();
        park->selected_coaster_index = coaster != nullptr ? park->coaster_index(coaster) : NO_COASTER_INDEX;
    }
    auto const may_close = confirm_close(&job);
    if (job.content().has_errors) {
        engine::show_job_messages(&job, job_message_level);
    }
    if (may_close) {
        Main::instance()->leave_edit();
        Main::instance()->show_main_menu();
    }
}

void open_park_in_editor(void const*, engine::JobState* job, engine::FilePath const* path) {
    InputBlockScope const input_block;
    WaitCursorScope const wait_cursor(engine::gui::is_initialized());
    engine::set_job_status(*job, "Open", engine::JobStatusStyle::plain);
    load_park(*job, *path);
    job->close_progress();
}

void Editor::file_open() {
    engine::JobState job;
    if (confirm_close(&job)) {
        std::vector<engine::FilePath> selected;
        std::uint8_t const mode = recent_parks_mode;
        if (obtain_park_browser(&mode)->run(&selected, false) == engine::gui::DialogResult::accepted && selected.size() == 1) {
            open_park_in_editor(nullptr, &job, selected.data());
        }
    }
    engine::show_job_messages(&job, job_message_level);
}

void Editor::file_save() {
    engine::JobState job;
    auto* const park = this->park.get();
    if (park == nullptr) {
        auto const text = internal_error_text("No park opened");
        job.add_error(text.c_str());
        engine::show_job_messages(&job, job_message_level);
        return;
    }
    auto* const coaster = this->coaster.get();
    park->selected_coaster_index = coaster != nullptr ? park->coaster_index(coaster) : NO_COASTER_INDEX;
    if (this->park->park_file().text.empty()) {
        auto const text = internal_error_text("Park file has no path");
        job.add_error(text.c_str());
        engine::show_job_messages(&job, job_message_level);
        return;
    }
    {
        WaitCursorScope const wait_cursor(engine::gui::is_initialized());
        if (save_editor_park(&job, this->park.get(), true) && is_park_modified()) {
            clear_park_modified();
            refresh_menu_pending = true;
            refresh_panels();
        }
        refresh_menu_pending = true;
        refresh_panels();
    }
    engine::show_job_messages(&job, job_message_level);
}

void Editor::file_close() {
    engine::JobState job;
    if (confirm_close(&job)) {
        set_tool_mode(EditorToolMode::select_modify);
        coaster.reset();
        scenery_path.clear();
        update_scenery_object();
        support_prefab_path.clear();
        chosen_support_prefab = nullptr;
        support_parameters[0] = 0;
        support_parameters[2] = 0;
        support_parameters[1] = 0;
        unload_park(job);
        if (is_park_modified()) {
            clear_park_modified();
            refresh_menu_pending = true;
            refresh_panels();
        }
    }
    engine::show_job_messages(&job, job_message_level);
    obtain_views()->refresh_views();
    refresh_menu_pending = true;
    redraw_pending = 1;
    refresh_panels();
}

void editor_command_file_clearrecent(EditorCommandClosure* closure) {
    auto* const editor = closure->editor;
    std::uint8_t const mode = recent_parks_mode;
    obtain_park_browser(&mode)->clear_recent_paths();
    editor->obtain_views()->refresh_views();
    editor->refresh_menu_pending = true;
    editor->redraw_pending = 1;
    editor->refresh_panels();
}

}
