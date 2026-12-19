#include "nolimits/editor_window_slot_owner.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui_event_callback.hpp"
#include "nolimits/editor_construction.hpp"
#include "nolimits/nl2mat_editor_window.hpp"
#include "nolimits/help_browser.hpp"

namespace nolimits {
EditorWindowSlotOwner::~EditorWindowSlotOwner() {
    if (window != nullptr && window->shown && !window->fading_out) {
        window->hide();
    }
}

EditorWindowSlotOwner::EditorWindowSlotOwner() : window(new NL2MATEditorWindow()) {}

bool EditorWindowSlotOwner::material_editor_shown() const {
    if (window == nullptr) {
        return false;
    }
    return window->shown;
}

void EditorWindowSlotOwner::show_material_editor() {
    if (window == nullptr || window->is_open()) {
        return;
    }
    if (shown_once) {
        window->set_centered(false);
    } else {
        shown_once = true;
    }
    window->show();
}

void EditorWindowSlotOwner::load_material_editor(engine::FilePath const* path) const {
    if (window == nullptr) {
        return;
    }
    static_cast<NL2MATEditorWindow*>(window.get())->open_file(path);
}
}
