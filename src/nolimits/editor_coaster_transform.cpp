#include "nolimits/editor_coaster_transform.hpp"

#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/editor_commands.hpp"
#include "nolimits/park.hpp"

namespace nolimits {

void editor_command_coaster_move(EditorCommandClosure* closure) {
    auto* const editor = closure->editor;
    if (editor->park == nullptr || editor->coaster == nullptr) {
        return;
    }
    editor->obtain_move_window()->show_unless_open();
}

void editor_command_coaster_mirror(EditorCommandClosure* closure) {
    auto* const editor = closure->editor;
    if (editor->park == nullptr || editor->coaster == nullptr) {
        return;
    }
    editor->obtain_mirror_window()->show_unless_open();
}

void editor_command_coaster_rotate(EditorCommandClosure* closure) {
    closure->editor->show_rotate_window();
}
}
