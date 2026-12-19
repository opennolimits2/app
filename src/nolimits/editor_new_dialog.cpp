#include "nolimits/editor_new_dialog.hpp"

#include "engine/file_path.hpp"
#include "nolimits/editor_base_new_dialog.hpp"
#include "nolimits/setup_dialog.hpp"

namespace nolimits {
EditorNewDialog::EditorNewDialog() : EditorBaseNewDialog(engine::FilePath("base:data/gui/editor/newwindow.xml")) {}

char const* EditorNewDialog::title() const {
    return "New Park";
}

char const* EditorNewDialog::question() const {
    return "Click on Yes to create a new park in\n%s";
}
}
