#include "nolimits/editor_tool_table.hpp"

#include "engine/job_state.hpp"
#include "nolimits/edit_view_input.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/editor_tool_icon.hpp"

namespace nolimits {
EditorToolIcon* EditorToolMap::icon_with_file(EditorToolMode tool) {
    auto const found = entries.find(tool);
    if (found == entries.end()) {
        return nullptr;
    }
    auto* const icon = &found->second.icon;
    if (icon->path.text.empty()) {
        return nullptr;
    }
    return icon;
}

EditorToolNames EditorToolMap::names(EditorToolMode tool) const {
    auto const position = entries.find(tool);
    if (position == entries.end()) {
        return {.text = "", .name = "", .label = "", .tooltip = ""};
    }
    auto const& value = position->second;
    return {.text = value.text.c_str(),
            .name = value.name.c_str(),
            .label = value.label.empty() ? value.text.c_str() : value.label.c_str(),
            .tooltip = value.tooltip.c_str(),
            .shortcut = value.shortcut};
}

engine::FilePath EditorToolMap::icon_path(EditorToolMode tool) const {
    engine::FilePath result;
    auto const position = entries.find(tool);
    if (position == entries.end()) {
        return result;
    }
    auto const& path = position->second.icon.path;
    if (!path.text.empty()) {
        result.assign(path);
    }
    return result;
}
}
