#include "nolimits/nl2sco_user_texture_dialog.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_window.hpp"
#include "nolimits/main.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/texture_browser.hpp"

#include <vector>

namespace nolimits {
NL2SCOUserTextureDialog::NL2SCOUserTextureDialog(engine::FilePath const* new_base_path) : base_path(*new_base_path) {
    engine::FilePath const layout_path("base:data/gui/editor/scenery/nl2scousertexturesetting.xml");
    load_path(layout_path, true);
}

bool NL2SCOUserTextureDialog::handle_pressed(engine::gui::GUIObject* source) {
    auto const pressed = source->has_identifier("usertexturebrowse.button");
    if (pressed) {
        browse();
    }
    return pressed;
}

void NL2SCOUserTextureDialog::exchange_data(engine::gui::DataExchange* exchange) {
    using namespace engine::gui;
    auto const path_flags = engine::gui::PathFieldFlag::validated | engine::gui::PathFieldFlag::forbids_blank;
    exchange->path("usertexturedefault.textfield", base_path, &slot.path, path_flags);
    exchange->string("usertexturelabel.textfield", &slot.label, true);
    exchange->string("usertexturedescription.textfield", &slot.description, true);
    exchange->validate_string_length_effect("usertexturelabel.textfield", 1, true);
    exchange->validate_path_effect("usertexturedefault.textfield", false, true, true);
}

void NL2SCOUserTextureDialog::browse() {
    engine::FilePath start;
    if (base_path.is_file_system_path()) {
        get_view_path("usertexturedefault.textfield", base_path, &start);
        if (start.text.empty()) {
            start.assign(base_path);
            start.append_component("texture.jpg");
        }
    }
    std::vector<engine::FilePath> selected;
    if (!start.text.empty()) {
        selected.push_back(start);
    }
    auto* const browser = open_texture_browser("Scene Object Base", &base_path, true, true, false, false);
    if (browser->run(&selected, true) == engine::gui::DialogResult::accepted) {
        set_view_path("usertexturedefault.textfield", base_path, *selected.data(), false, false);
    }
}
}
