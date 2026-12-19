#include "engine/gui/gui_message_dialog.hpp"
#include "nolimits/nl2mat_editor_window.hpp"

#include "nolimits/editor_import_coaster.hpp"
#include "nolimits/environment_editor_dialog.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/material_browser.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/nl2mat_material_program.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/terrain_setup_browsers.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace nolimits {

namespace {

constexpr std::size_t FOOTSTEP_SOUND_COUNT = 4;

}

MultiBrowserDialog* open_park_material_browser() {
    if (Editor::current_park() != nullptr && park_package == nullptr) {
        auto const base = park_file_path();
        return open_material_browser(true, "Park Base", base, true);
    }
    engine::FilePath const empty;
    return open_material_browser(true, nullptr, empty, false);
}

void NL2MATEditorWindow::browse_footstep_sounds() {
    std::vector<engine::FilePath> selected;
    auto* const browser = open_footstep_sound_browser();
    get_view_path_list("footstepsounds.textfield", program->directory, &selected);
    if (browser->run(&selected, true) != engine::gui::DialogResult::accepted) {
        return;
    }
    if (selected.size() == FOOTSTEP_SOUND_COUNT) {
        set_view_path_list("footstepsounds.textfield", program->directory, selected, false, true);
        mark_modified();
        return;
    }
    auto const buttons = engine::gui::MessageDialogFlag::ok | engine::gui::MessageDialogFlag::info_icon;
    engine::gui::MessageDialog::show_modal("Select footstep sounds", "Exactly 4 files need to be selected", &buttons);
}

}
