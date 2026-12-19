#include "nolimits/editor_tool_table.hpp"

#include "nolimits/editor_tool_icon.hpp"

#include <array>

namespace nolimits {

namespace {

constexpr engine::Vector2<float> SELECT_MODIFY_POSITION{.x = 0.0390625f, .y = 0.0390625f};
constexpr engine::Vector2<float> default_icon_position{.x = 0.1328125f, .y = 0.052734375f};
constexpr engine::Vector2<float> ROTATE_ICON_POSITION{.x = 0.1015625f, .y = 0.203125f};
constexpr engine::Vector2<float> PAINT_LAYER_ICON_POSITION{.x = 0.234375f, .y = 0.279296875f};
constexpr engine::Vector2<float> ERASE_LAYER_ICON_POSITION{.x = 0.220703125f, .y = 0.7734375f};
constexpr engine::Vector2<float> ADD_PATH_ICON_POSITION{.x = 0.01953125f, .y = 0.01953125f};
constexpr engine::Vector2<float> BULLDOZE_ICON_POSITION{.x = 0.22265625f, .y = 0.615234375f};
constexpr engine::Vector2<float> SAMPLE_PATH_ICON_POSITION{.x = 0.048484847f, .y = 0.78585857f};

struct ToolDefinition {
    EditorToolMode tool;
    char const* name;
    char const* text;
    char const* icon;
    engine::Vector2<float> position;
    MenuShortcut shortcut;
    char const* tooltip;
    char const* label;
};

constexpr std::array TOOL_DEFINITIONS = {
    ToolDefinition{EditorToolMode::select_modify, "edit.mode.selectmodify", "Select/Modify", "select_modify.png", SELECT_MODIFY_POSITION, {.key = ' '}, "Edit mode for selecting and moving objects", ""},
    ToolDefinition{EditorToolMode::add_scenery, "edit.mode.addscenery", "Add Scene Object", "add_object.png", default_icon_position, {.key = 'c'}, "", ""},
    ToolDefinition{EditorToolMode::add_vertex, "edit.mode.addvertex", "Add Vertex", "add_vertex.png", default_icon_position, {.key = 'l'}, "", ""},
    ToolDefinition{EditorToolMode::insert_vertex, "edit.mode.insertvertex", "Insert Vertex", "insert_vertex.png", default_icon_position, {.key = 'i'}, "", ""},
    ToolDefinition{EditorToolMode::rotate, "edit.mode.rotate", "Rotate", "rotate.png", ROTATE_ICON_POSITION, {.key = 'r'}, "", ""},
    ToolDefinition{EditorToolMode::start_vertex, "edit.mode.startvertex", "New Vertex", "start_vertex.png", default_icon_position, {.scan_code = 0x43}, "", ""},
    ToolDefinition{EditorToolMode::add_flange, "edit.mode.addflange", "Add Flange", "add_flange.png", default_icon_position, {.key = 'q'}, "", ""},
    ToolDefinition{EditorToolMode::add_four_dimensional_parameter, "edit.mode.add4dparameter", "Add 4D-Parameter", "add_4d_parameter.png", default_icon_position, {}, "", ""},
    ToolDefinition{EditorToolMode::add_beam, "edit.mode.addbeam", "Add Beam", "add_beam.png", default_icon_position, {.key = 'b'}, "", ""},
    ToolDefinition{EditorToolMode::add_beam_node, "edit.mode.addbeamnode", "Add Beam Node", "add_beam_node.png", default_icon_position, {.key = 'x'}, "", ""},
    ToolDefinition{EditorToolMode::click_paste, "edit.mode.clickpaste", "Click Paste", "add_defined.png", default_icon_position, {.key = 'v'}, "", ""},
    ToolDefinition{EditorToolMode::add_footer, "edit.mode.addfooter", "Add Footer", "add_footer.png", default_icon_position, {.key = 'f'}, "", ""},
    ToolDefinition{EditorToolMode::add_free_node, "edit.mode.addfreenode", "Add Free Node", "add_free_node.png", default_icon_position, {.key = 'e'}, "", ""},
    ToolDefinition{EditorToolMode::add_support_prefab, "edit.mode.addsupportprefab", "Add Support Prefab", "add_prefab.png", default_icon_position, {.key = 'p'}, "", ""},
    ToolDefinition{EditorToolMode::add_rail_node, "edit.mode.addrailnode", "Add Rail Connector", "add_rail_connector.png", default_icon_position, {.key = 'z'}, "", ""},
    ToolDefinition{EditorToolMode::add_roll, "edit.mode.addroll", "Add Roll", "add_roll.png", default_icon_position, {.key = 'o'}, "", ""},
    ToolDefinition{EditorToolMode::add_special_track, "edit.mode.addspecialtrack", "Add Special Track", "add_special_track.png", default_icon_position, {}, "", ""},
    ToolDefinition{EditorToolMode::add_seg_style_separator, "edit.mode.addsegstyleseparator", "Add Style Separator", "add_style_separator.png", default_icon_position, {}, "", ""},
    ToolDefinition{EditorToolMode::add_track_trigger, "edit.mode.addtracktrigger", "Add Track Trigger", "add_trigger.png", default_icon_position, {}, "", ""},
    ToolDefinition{EditorToolMode::add_sec_type_separator, "edit.mode.addsectypeseparator", "Add Type Separator", "add_type_separator.png", default_icon_position, {}, "", ""},
    ToolDefinition{EditorToolMode::modify_terrain_markers, "edit.mode.modifyterrainmarkers", "Modify Terrain Markers", "modify_markers.png", default_icon_position, {.key = 't'}, "", "Modify Markers"},
    ToolDefinition{EditorToolMode::paint_terrain_layer, "edit.mode.paintterrainlayer", "Paint Terrain Layer", "paint_layer.png", PAINT_LAYER_ICON_POSITION, {.key = 'n'}, "", "Paint Layer"},
    ToolDefinition{EditorToolMode::erase_terrain_layer, "edit.mode.eraseterrainlayer", "Erase Terrain Layer", "eraser_4355208.png", ERASE_LAYER_ICON_POSITION, {.key = 'n', .modifier = engine::KeyCode::command}, "", "Erase Layer"},
    ToolDefinition{EditorToolMode::set_terrain_markers, "edit.mode.setterrainmarkers", "Set Terrain Markers", "set_markers.png", default_icon_position, {.key = 'm'}, "", "Set Markers"},
    ToolDefinition{EditorToolMode::add_path, "edit.mode.addpath", "Add Path", "add_path.png", ADD_PATH_ICON_POSITION, {.key = 'j'}, "Add a path object using current style settings", ""},
    ToolDefinition{EditorToolMode::bulldoze, "edit.mode.bulldoze", "Bulldoze Path", "bulldozer.png", BULLDOZE_ICON_POSITION, {.key = 'k'}, "Delete a path by clicking on it", ""},
    ToolDefinition{EditorToolMode::change_path, "edit.mode.changepath", "Change Path", "paint_layer.png", PAINT_LAYER_ICON_POSITION, {.key = 'j', .modifier = engine::KeyCode::shift},
                   "Apply current material and style settings to existing path, by clicking on it", ""},
    ToolDefinition{EditorToolMode::sample_path, "edit.mode.samplepath", "Sample Path", "dropper_16534216.png", SAMPLE_PATH_ICON_POSITION, {.key = 'k', .modifier = engine::KeyCode::shift},
                   "Take settings from existing path by clicking on it", ""},
};

}

EditorToolTable::EditorToolTable() {
    for (auto const& definition : TOOL_DEFINITIONS) {
        auto& value = tools.entries[definition.tool];
        value.name.assign(definition.name);
        value.text.assign(definition.text);
        value.tooltip.assign(definition.tooltip);
        value.label.assign(definition.label);
        value.icon.set_file("base:data/cursors", definition.icon, &definition.position);
        value.shortcut = definition.shortcut;
    }
}

}
