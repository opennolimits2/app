#pragma once

#include <array>
#include <cstdint>

namespace nolimits {

enum class EditorToolMode {
    none,
    select_modify,
    rotate,
    set_terrain_markers,
    modify_terrain_markers,
    paint_terrain_layer,
    erase_terrain_layer,
    add_scenery,
    start_vertex,
    add_vertex,
    insert_vertex,
    add_roll,
    add_sec_type_separator,
    add_seg_style_separator,
    add_four_dimensional_parameter,
    add_track_trigger,
    add_special_track,
    add_free_node,
    add_rail_node,
    add_footer,
    add_beam_node,
    add_flange,
    add_beam,
    add_support_prefab,
    click_paste,
    element_editing,
    add_path,
    bulldoze,
    change_path,
    sample_path,
};

inline constexpr std::array editor_tool_modes = {
    EditorToolMode::select_modify, EditorToolMode::rotate, EditorToolMode::set_terrain_markers, EditorToolMode::modify_terrain_markers,
    EditorToolMode::paint_terrain_layer, EditorToolMode::erase_terrain_layer, EditorToolMode::add_scenery, EditorToolMode::start_vertex,
    EditorToolMode::add_vertex, EditorToolMode::insert_vertex, EditorToolMode::add_roll, EditorToolMode::add_sec_type_separator, EditorToolMode::add_seg_style_separator,
    EditorToolMode::add_four_dimensional_parameter, EditorToolMode::add_track_trigger, EditorToolMode::add_special_track, EditorToolMode::add_free_node,
    EditorToolMode::add_rail_node, EditorToolMode::add_footer, EditorToolMode::add_beam_node, EditorToolMode::add_flange,
    EditorToolMode::add_beam, EditorToolMode::add_support_prefab, EditorToolMode::click_paste, EditorToolMode::element_editing,
    EditorToolMode::add_path, EditorToolMode::bulldoze, EditorToolMode::change_path, EditorToolMode::sample_path,
};

}
