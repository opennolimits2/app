#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/system_cursor.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "nolimits/editor_tool_icon.hpp"
#include "nolimits/editor_tool_mode.hpp"
#include "nolimits/menu_shortcuts.hpp"
#include "nolimits/path_texture_selection.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>

namespace nolimits {
struct BitmapCache;
struct Paths;

struct EditorMessage {
    std::string text;
    bool satisfied = false;
};

struct EditorToolValue {
    std::string text;
    std::string name;
    std::string tooltip;
    std::string label;
    EditorToolIcon icon;
    MenuShortcut shortcut;
};

struct EditorToolNames {
    char const* text = nullptr;
    char const* name = nullptr;
    char const* label = nullptr;
    char const* tooltip = nullptr;
    MenuShortcut shortcut;
};

struct EditorToolMap {
    std::map<EditorToolMode, EditorToolValue> entries;

    EditorToolNames names(EditorToolMode tool) const;
    engine::FilePath icon_path(EditorToolMode tool) const;
    EditorToolIcon* icon_with_file(EditorToolMode tool);
};

struct EditorToolTable {
    EditorToolMap tools;
    PathTextureSelection texture_selection{.path_width = 0.0f, .curved_mode = false, .end_mode = false, .adjust_terrain = true, .change_width = false, .texture_index = 0xff, .curb_style = 0xff};

    EditorToolTable();
};

struct EditorProfileEntry {
    std::string name;
    std::uint16_t type = 0;
};

struct EditorColorSourceRemap {
    std::uint8_t from = 0;
    std::uint8_t to = 0;
};

struct EditorSupportLayoutRemap {
    std::int32_t from = 0;
    std::int32_t to = 0;
};

struct EditorProfileOption {
    std::string name;
    std::int32_t type = 0;
    bool fallback = false;
};

}
