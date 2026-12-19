#include "engine/gui/gui_window.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/editor_event.hpp"
#include "nolimits/editor_panel_guards.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/path_texture_selection.hpp"
#include "nolimits/unit_system.hpp"

#include <cstdint>

namespace nolimits {
void Editor::set_path_width(PathWidthSource source, std::int32_t value, float width) {
    if (path_width_locked) {
        return;
    }
    FlagGuard guard(path_width_locked);
    auto* const window = paths_window.get();
    if (window == nullptr) {
        return;
    }
    auto& stored_width = tool_table->texture_selection.path_width;
    if (source == PathWidthSource::refresh) {
        stored_width = width;
        window->set_view_integer("edit.path.width.slider", value);
        paths_window->set_view_numeric("edit.path.width.textfield", static_cast<double>(width));
        paths_window->set_view_text("edit.path.width.label", current_length_unit_name());
        return;
    }
    if (source == PathWidthSource::slider) {
        auto const option_width = PathTextureSelection::width_option(unit_system()->is_imperial(), value);
        stored_width = option_width;
        paths_window->set_view_numeric("edit.path.width.textfield", static_cast<double>(option_width));
        return;
    }
    if (source == PathWidthSource::selection) {
        window->set_view_integer("edit.path.width.slider", PathTextureSelection::nearest_width_option(unit_system()->is_imperial(), stored_width));
        paths_window->set_view_numeric("edit.path.width.textfield", static_cast<double>(stored_width));
        return;
    }
    stored_width = width;
    paths_window->set_view_integer("edit.path.width.slider", PathTextureSelection::nearest_width_option(unit_system()->is_imperial(), width));
}
}
