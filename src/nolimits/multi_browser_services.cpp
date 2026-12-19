#include "nolimits/multi_browser.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/file_dialog.hpp"
#include "engine/gui/gui_default_paths.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "nolimits/application.hpp"
#include "nolimits/setup_dialog.hpp"

#include <cstdint>
#include <new>
#include <string>
#include <vector>

namespace nolimits {

engine::gui::DialogResult choose_files(engine::gui::FileDialogFlag const* flags, char const* title, char const* default_extension, char const* identifier, engine::FilePath const* directory,
                          char const* filter, std::vector<engine::FilePath>* chosen, engine::RefObject* loader_object) {
    engine::FilePath start_path;
    engine::FilePath initial_file;
    auto const selects_folder = has_flag(*flags, engine::gui::FileDialogFlag::select_folder);
    auto needs_default_path = true;
    if (!directory->text.empty()) {
        if (selects_folder) {
            start_path.assign(*directory);
            needs_default_path = false;
        } else {
            directory->get_directory(start_path);
            initial_file.assign(*directory);
            initial_file.reduce_to_file_name();
            needs_default_path = initial_file.text.empty();
        }
    }
    if (needs_default_path) {
        engine::gui::GuiDefaultPaths::instance().get_default_path(identifier != nullptr ? identifier : "", start_path);
    }
    auto const requested_flags = *flags;
    engine::IntrusivePointer<engine::gui::FileDialog> const dialog{
        new engine::gui::FileDialog(&requested_flags, title, default_extension, &start_path, &initial_file, filter, loader_object)};
    auto const result = dialog->run_modal();
    if (result == engine::gui::DialogResult::accepted) {
        if (&dialog->chosen_paths != chosen) {
            chosen->clear();
            for (auto const& path : dialog->chosen_paths) {
                chosen->emplace_back(path);
            }
        }
        if (identifier != nullptr && !chosen->empty()) {
            start_path.assign((*chosen)[0]);
            if (!selects_folder) {
                start_path.reduce_to_directory();
            }
            engine::gui::GuiDefaultPaths::instance().set_default_path(identifier, start_path);
        }
    } else {
        chosen->clear();
    }
    return result;
}

bool choose_folder_dialog(char const* title, char const* identifier, engine::FilePath const* initial, engine::FilePath* result) {
    std::vector<engine::FilePath> chosen;
    result->clear();
    auto const flags = engine::gui::FileDialogFlag::select_folder;
    auto const accepted = choose_files(&flags, title, nullptr, identifier, initial, nullptr, &chosen, nullptr) == engine::gui::DialogResult::accepted;
    auto const chose_one = accepted && chosen.size() == 1;
    if (chose_one) {
        result->assign_moved(chosen[0]);
    }
    return chose_one;
}

}
