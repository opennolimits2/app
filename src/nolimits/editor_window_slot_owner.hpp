#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/intrusive_pointer.hpp"

namespace nolimits {
struct EditorWindowSlotOwner {
    engine::IntrusivePointer<engine::gui::Window> window;
    bool shown_once = false;

    EditorWindowSlotOwner();
    EditorWindowSlotOwner(EditorWindowSlotOwner const&) = delete;
    EditorWindowSlotOwner& operator=(EditorWindowSlotOwner const&) = delete;
    ~EditorWindowSlotOwner();
    bool material_editor_shown() const;
    void show_material_editor();
    void load_material_editor(engine::FilePath const* path) const;
};
}
