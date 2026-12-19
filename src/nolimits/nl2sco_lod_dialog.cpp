#include "nolimits/nl2sco_lod_dialog.hpp"
#include "nolimits/nl2sco_editor_window.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui_object.hpp"
#include "nolimits/editor_scenery_commands.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/unit_system_calls.hpp"

#include <memory>
#include <string>
#include <vector>

namespace nolimits {

NL2SCOLodDialog::NL2SCOLodDialog(engine::FilePath const* new_base_path) : base_path(new_base_path) {
    engine::FilePath const layout_path("base:data/gui/editor/scenery/nl2scolodwindow.xml");
    load_path(layout_path, true);
}

bool NL2SCOLodDialog::handle_pressed(engine::gui::GUIObject* source) {
    auto const pressed = source->has_identifier("browsemodel.button");
    if (pressed) {
        browse();
    }
    return pressed;
}

void NL2SCOLodDialog::exchange_data(engine::gui::DataExchange* exchange) {
    using namespace engine::gui;
    auto const path_flags = engine::gui::PathFieldFlag::validated | engine::gui::PathFieldFlag::forbids_blank;
    exchange->path("model.textfield", *base_path, &lod.path, path_flags);
    exchange->converted_float("distance.textfield", &lod.distance, unit_system().get()->distance_converter());
    exchange->set_label_text("distanceunit.label", unit_system().get()->length_unit_name());
    validate_sign_effect(exchange, "distance.textfield", false);
}

void NL2SCOLodDialog::browse() {
    std::vector<engine::FilePath> chosen;
    engine::FilePath start;
    if (base_path->is_file_system_path()) {
        get_view_path("model.textfield", *base_path, &start);
        if (start.text.empty()) {
            start.assign(*base_path);
            start.append_component("model.3ds");
        }
    }
    auto const flags = engine::gui::FileDialogFlag::open | engine::gui::FileDialogFlag::restrict_to_start_path;
    auto formats = -2;
    auto const filter = scene_object_file_filter(&formats);
    auto const result = choose_files(&flags, "Select 3D Model File", nullptr, nullptr, &start, filter.c_str(), &chosen, nullptr);
    if (result == engine::gui::DialogResult::accepted) {
        set_view_path("model.textfield", *base_path, chosen.front(), false, false);
    }
}

}
