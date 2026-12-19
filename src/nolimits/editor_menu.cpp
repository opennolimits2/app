#include "nolimits/editor_menu.hpp"

#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_pop_up_menu.hpp"
#include "engine/gui/gui_rect_element_object.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/common_view.hpp"
#include "nolimits/count_selected_pick_object_iterator.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/edit_view.hpp"
#include "nolimits/editor_panel_guards.hpp"
#include "nolimits/editor_path_list.hpp"
#include "nolimits/editor_track_common_view.hpp"
#include "nolimits/environment.hpp"
#include "nolimits/main.hpp"
#include "nolimits/menu_shortcuts.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/section.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/track_vertex.hpp"

#include <array>
#include <cstdint>
#include <string>

namespace nolimits {
namespace {

using Message = EditorMessageIndex;

}

template <typename... Indices>
void Editor::apply_messages(engine::gui::Window* window, char const* identifier, Indices... indices) {
    std::array<EditorMessage*, sizeof...(indices)> selected_messages = {&message(indices)...};
    apply_messages_to_object(window, identifier, selected_messages.data(), selected_messages.size());
}

template <typename... Indices>
void Editor::apply_tool_messages(engine::gui::Window* window, EditorToolMode tool, Indices... indices) {
    apply_messages(window, tool_names(tool).name, indices...);
}

void Editor::update_park_window() {
    auto* const window = create_park_side_window();
    if (window == nullptr) {
        return;
    }
    apply_messages(window, "edit.park.settings", Message::park_needed);
    apply_messages(window, "edit.park.environment", Message::park_needed, Message::package_not_editable);
    apply_messages(window, "edit.park.overlays", Message::park_needed, Message::package_not_editable);
    apply_messages(window, "edit.park.initialview.combobox", Message::park_needed, Message::package_not_editable);
    apply_messages(window, "edit.park.initialview.label", Message::park_needed, Message::package_not_editable);
    apply_messages(window, "edit.park.setinitialpos.button", Message::park_needed, Message::package_not_editable, Message::perspective_view_needed);
    apply_messages(window, "edit.park.resetinitialpos.button", Message::park_needed, Message::package_not_editable);
    apply_messages(window, "edit.park.movetoinitialpos.button", Message::park_needed, Message::perspective_view_needed);
    auto const* const current_park = park.get();
    window->set_view_integer("edit.park.initialview.combobox", current_park != nullptr ? static_cast<std::int32_t>(current_park->initial_view) : 0);
}

void Editor::update_terrain_window() {
    refresh_terrain_tools();
    auto* const window = create_terrain_side_window();
    if (window == nullptr) {
        return;
    }
    apply_messages(window, "edit.terrain.settings", Message::park_needed, Message::package_not_editable, Message::terrain_needed);
    apply_messages(window, "edit.terrain.generate", Message::park_needed, Message::package_not_editable, Message::terrain_needed);
    apply_messages(window, "edit.terrain.shadows", Message::park_needed, Message::package_not_editable);
    apply_messages(window, "edit.terrain.recomputebackground", Message::park_needed, Message::package_not_editable, Message::background_not_generated);
    apply_messages(window, "edit.terrain.autopaint", Message::park_needed, Message::package_not_editable, Message::terrain_needed);
    apply_messages(window, "edit.terrain.setheight", Message::park_needed, Message::package_not_editable, Message::terrain_needed);
    apply_messages(window, "edit.terrain.smooth", Message::park_needed, Message::package_not_editable, Message::terrain_needed);
    apply_messages(window, "edit.terrain.choosemarkerarea", Message::park_needed, Message::package_not_editable);
    apply_messages(window, "edit.terrain.chooselayer", Message::park_needed, Message::package_not_editable);
    apply_messages(window, "edit.terrain.selectrectmarkers", Message::park_needed, Message::package_not_editable);
    apply_messages(window, "edit.terrain.clearmarkers", Message::park_needed, Message::package_not_editable);
    apply_messages(window, "edit.terrain.flatten.button", Message::park_needed, Message::package_not_editable, Message::terrain_needed);
    window->set_view_boolean("edit.terrain.autosmooth.checkbox", terrain_auto_smooth);
    window->set_view_boolean("edit.terrain.autopaint.checkbox", Terrain::automatic_painting);
}

void Editor::update_coaster_window(bool wireframe_hidden) {
    auto* const window = create_coaster_side_window();
    refresh_coaster_window();
    if (window == nullptr) {
        return;
    }
    apply_messages(window, "edit.coaster.new", Message::park_needed, Message::package_not_editable);
    apply_messages(window, "edit.coaster.importcoaster", Message::park_needed, Message::package_not_editable);
    apply_messages(window, "edit.coaster.delete", Message::park_needed, Message::package_not_editable, Message::coaster_selected_needed);
    apply_messages(window, "edit.coaster.properties", Message::park_needed, Message::package_not_editable, Message::coaster_selected_needed);
    apply_messages(window, "edit.coaster.currentcoaster.combobox", Message::park_needed, Message::package_not_editable,
                   Message::coaster_available_needed);
    apply_messages(window, "edit.coaster.move", Message::park_needed, Message::package_not_editable, Message::coaster_selected_needed,
                   Message::coaster_unfreeze_needed);
    apply_messages(window, "edit.coaster.mirror", Message::park_needed, Message::package_not_editable, Message::coaster_selected_needed,
                   Message::coaster_unfreeze_needed);
    apply_messages(window, "edit.coaster.rotate", Message::park_needed, Message::package_not_editable, Message::coaster_selected_needed,
                   Message::coaster_unfreeze_needed);
    apply_messages(window, "edit.coaster.togglefreeze", Message::park_needed, Message::package_not_editable, Message::coaster_selected_needed);
    auto toggle_freeze = window->find_view("edit.coaster.togglefreeze");
    if (toggle_freeze.get() != nullptr) {
        auto const frozen = coaster != nullptr && coaster->frozen;
        toggle_freeze->set_text(frozen ? "Unfreeze" : "Freeze");
        toggle_freeze->set_tooltip(frozen ? "Destroy full display and allow editing" : "Create full display (will disallow editing)");
        MenuShortcut{.key = 'f', .modifier = engine::KeyCode::command}.assign_with_hint(*toggle_freeze);
    }
    apply_messages(window, "edit.coaster.hidewireframe", Message::park_needed, Message::package_not_editable, Message::coaster_selected_needed,
                   Message::coaster_unfreeze_needed);
    window->set_view_boolean("edit.coaster.hidewireframe", wireframe_hidden);
}

void Editor::update_scenery_window() {
    auto* const window = create_scenery_side_window();
    if (window == nullptr) {
        return;
    }
    apply_messages(window, "edit.scenery.reload", Message::park_needed, Message::package_not_editable, Message::scene_objects_needed);
    apply_messages(window, "edit.scenery.choose", Message::park_needed, Message::package_not_editable);
    apply_messages(window, "edit.scenery.choosefromselected", Message::park_needed, Message::package_not_editable,
                   Message::single_scene_object_needed);
    window->set_view_boolean("edit.scenery.addonplane.checkbox", scenery_add_on_plane);
}

void Editor::update_import_export_window() {
    auto* const window = create_import_export_side_window();
    if (window == nullptr) {
        return;
    }
    apply_messages(window, "edit.importexport.importtrack", Message::park_needed, Message::package_not_editable,
                   Message::coaster_available_needed, Message::coaster_selected_needed, Message::coaster_unfreeze_needed);
    apply_messages(window, "edit.importexport.exporttrack", Message::park_needed, Message::coaster_available_needed,
                   Message::coaster_selected_needed);
    apply_messages(window, "edit.importexport.exporttrackspeeds", Message::park_needed, Message::coaster_available_needed,
                   Message::coaster_selected_needed);
    apply_messages(window, "edit.importexport.exporttracksections", Message::park_needed, Message::coaster_available_needed,
                   Message::coaster_selected_needed);
    apply_messages(window, "edit.importexport.importsupports", Message::park_needed, Message::package_not_editable,
                   Message::coaster_available_needed, Message::coaster_selected_needed, Message::coaster_unfreeze_needed);
    apply_messages(window, "edit.importexport.exportsupports", Message::park_needed, Message::coaster_available_needed,
                   Message::coaster_selected_needed);
    apply_messages(window, "edit.importexport.importterrain", Message::park_needed, Message::package_not_editable);
    apply_messages(window, "edit.importexport.exportterrain", Message::park_needed);
    apply_messages(window, "edit.importexport.terrainfromscenery", Message::park_needed, Message::package_not_editable,
                   Message::single_scene_object_needed);
    apply_messages(window, "edit.importexport.exportterrainlayer", Message::park_needed);
    apply_messages(window, "edit.importexport.importscenery", Message::park_needed, Message::package_not_editable);
    apply_messages(window, "edit.importexport.exportscenery", Message::park_needed);
}

void Editor::update_track_window(std::string& straight_text) {
    auto* const window = create_track_side_window();
    if (window == nullptr) {
        return;
    }
    apply_messages(window, "edit.track.connect", Message::park_needed, Message::package_not_editable, Message::coaster_selected_needed,
                   Message::coaster_unfreeze_needed, Message::two_track_ends_needed);
    apply_messages(window, "edit.track.splitup", Message::park_needed, Message::package_not_editable, Message::coaster_selected_needed,
                   Message::coaster_unfreeze_needed, Message::vertex_selected_needed);
    apply_messages(window, "edit.track.makestraight", Message::park_needed, Message::package_not_editable, Message::coaster_selected_needed,
                   Message::coaster_unfreeze_needed, Message::vertex_series_selected_needed);
    straight_text.assign("Make Straight 2D");
    if (hover_view != nullptr && hover_view->active_view != nullptr) {
        straight_text.append(" (");
        straight_text.append(hover_view->active_view->orthogonal ? hover_view->active_view->name() : "Top");
        straight_text.push_back(')');
    }
    window->set_view_text_string("edit.track.makestraight2d", &straight_text);
    apply_messages(window, "edit.track.makestraight2d", Message::park_needed, Message::package_not_editable, Message::coaster_selected_needed,
                   Message::coaster_unfreeze_needed, Message::vertex_series_selected_needed);
    apply_messages(window, "edit.track.sectiontype", Message::park_needed, Message::package_not_editable, Message::coaster_selected_needed,
                   Message::coaster_unfreeze_needed, Message::segment_section_needed, Message::section_type_not_changeable);
    apply_messages(window, "edit.track.sectionsettings", Message::park_needed, Message::package_not_editable, Message::coaster_selected_needed,
                   Message::coaster_unfreeze_needed, Message::segment_section_needed, Message::section_without_settings);
    apply_messages(window, "edit.track.segmentsettings", Message::park_needed, Message::package_not_editable, Message::coaster_selected_needed,
                   Message::coaster_unfreeze_needed, Message::segment_needed);
}

void Editor::update_element_window() {
    auto* const window = create_element_side_window();
    if (window == nullptr) {
        return;
    }
    apply_messages(window, "edit.element.addelement", Message::park_needed, Message::package_not_editable, Message::coaster_selected_needed,
                   Message::coaster_unfreeze_needed);
    apply_messages(window, "edit.element.forcevectordesigner.button", Message::park_needed, Message::package_not_editable,
                   Message::coaster_selected_needed, Message::coaster_unfreeze_needed, Message::standard_track_end_needed);
    apply_messages(window, "edit.element.newformulaelement.button", Message::park_needed, Message::package_not_editable,
                   Message::coaster_selected_needed, Message::coaster_unfreeze_needed);
    apply_messages(window, "edit.element.savetrack", Message::park_needed, Message::package_not_editable, Message::coaster_selected_needed,
                   Message::coaster_unfreeze_needed, Message::vertex_series_needed);
    apply_messages(window, "edit.element.depump", Message::park_needed, Message::package_not_editable, Message::coaster_selected_needed,
                   Message::coaster_unfreeze_needed, Message::vertices_needed);
    apply_messages(window, "choosespecialtrack.button", Message::park_needed, Message::package_not_editable, Message::coaster_selected_needed,
                   Message::coaster_unfreeze_needed);
    apply_messages(window, "specialtrackproperties.button", Message::park_needed, Message::package_not_editable,
                   Message::coaster_selected_needed, Message::coaster_unfreeze_needed, Message::special_track_selected_needed);
    auto view = window->find_view(tool_names(EditorToolMode::add_special_track).name);
    if (view.get() == nullptr) {
        return;
    }
    set_special_track_text(view.get());
}

void Editor::update_supports_window() {
    auto* const window = create_supports_side_window();
    if (window == nullptr) {
        return;
    }
    apply_messages(window, "edit.supports.chooseprefab", Message::park_needed, Message::package_not_editable);
    apply_messages(window, "edit.supports.cursup.image", Message::park_needed, Message::package_not_editable);
    apply_messages(window, "edit.supports.define", Message::park_needed, Message::package_not_editable, Message::coaster_selected_needed,
                   Message::coaster_unfreeze_needed, Message::supports_needed);
    apply_messages(window, "edit.supports.atomizeprefab", Message::park_needed, Message::package_not_editable,
                   Message::coaster_selected_needed, Message::coaster_unfreeze_needed, Message::support_prefab_needed);
    apply_messages(window, "edit.supports.woodengenerator", Message::park_needed, Message::package_not_editable,
                   Message::coaster_selected_needed, Message::coaster_unfreeze_needed);
    apply_messages(window, "edit.supports.cleargenerated", Message::park_needed, Message::package_not_editable,
                   Message::coaster_selected_needed, Message::coaster_unfreeze_needed);
    apply_messages(window, "edit.supports.beamnodetofreenode", Message::park_needed, Message::package_not_editable,
                   Message::coaster_selected_needed, Message::coaster_unfreeze_needed, Message::beam_node_needed);
}

void Editor::apply_tool_window_messages(engine::gui::Window* window) {
    apply_tool_messages(window, EditorToolMode::select_modify, Message::park_needed, Message::package_not_editable);
    apply_tool_messages(window, EditorToolMode::rotate, Message::park_needed, Message::package_not_editable, Message::object_selected_needed);
    for (auto const tool : {EditorToolMode::start_vertex, EditorToolMode::add_vertex, EditorToolMode::insert_vertex, EditorToolMode::add_roll,
                            EditorToolMode::add_sec_type_separator, EditorToolMode::add_seg_style_separator, EditorToolMode::add_four_dimensional_parameter,
                            EditorToolMode::add_track_trigger, EditorToolMode::add_beam, EditorToolMode::add_free_node, EditorToolMode::add_rail_node,
                            EditorToolMode::add_footer, EditorToolMode::add_beam_node, EditorToolMode::add_flange}) {
        apply_tool_messages(window, tool, Message::park_needed, Message::package_not_editable, Message::coaster_selected_needed,
                            Message::coaster_unfreeze_needed);
    }
    apply_tool_messages(window, EditorToolMode::add_support_prefab, Message::park_needed, Message::package_not_editable, Message::coaster_selected_needed,
                        Message::coaster_unfreeze_needed, Message::support_prefab_not_chosen);
    apply_tool_messages(window, EditorToolMode::click_paste, Message::park_needed, Message::package_not_editable, Message::clipboard_empty_second);
    apply_tool_messages(window, EditorToolMode::add_special_track, Message::park_needed, Message::package_not_editable, Message::coaster_selected_needed,
                        Message::coaster_unfreeze_needed, Message::special_track_type_needed);
    apply_tool_messages(window, EditorToolMode::add_scenery, Message::park_needed, Message::package_not_editable, Message::scene_object_not_chosen);
    for (auto const tool : {EditorToolMode::modify_terrain_markers, EditorToolMode::set_terrain_markers, EditorToolMode::paint_terrain_layer,
                            EditorToolMode::erase_terrain_layer, EditorToolMode::add_path, EditorToolMode::bulldoze, EditorToolMode::change_path,
                            EditorToolMode::sample_path}) {
        apply_tool_messages(window, tool, Message::park_needed, Message::package_not_editable);
    }
}

void Editor::update_scenery_object_properties() {
    auto* const panel = panel_windows[0].get();
    if (!is_panel_shown(panel)) {
        return;
    }
    for (auto const* const identifier : {"posx.textfield", "posy.textfield", "posz.textfield"}) {
        apply_messages(panel, identifier, Message::single_scene_object_needed);
    }
    apply_messages(panel, "scalex.textfield", Message::single_scene_object_needed, Message::scale_not_editable);
    apply_messages(panel, "scaley.textfield", Message::single_scene_object_needed, Message::uniform_scale_active);
    apply_messages(panel, "scalez.textfield", Message::single_scene_object_needed, Message::uniform_scale_active);
    apply_messages(panel, "uniformscale.checkbox", Message::single_scene_object_needed, Message::scale_not_editable, Message::uniform_scale_forced);
    for (auto const* const identifier : {"rotx.textfield", "roty.textfield", "rotz.textfield"}) {
        apply_messages(panel, identifier, Message::single_scene_object_needed, Message::rotation_not_editable);
    }
    for (auto const* const identifier : {"dimtunnel.checkbox", "lockinstance.checkbox", "hide.checkbox", "lockonterrain.checkbox", "browsescopath.button"}) {
        apply_messages(panel, identifier, Message::single_scene_object_needed);
    }
    update_scenery_object_panel();
}

void Editor::update_vertex_properties() {
    auto* const panel = panel_windows[2].get();
    if (!is_panel_shown(panel)) {
        return;
    }
    apply_messages(panel, "locked.checkbox", Message::coaster_available_needed, Message::single_vertex_needed);
    apply_messages(panel, "strict.checkbox", Message::coaster_available_needed, Message::single_vertex_needed, Message::vertex_not_restrictable);
    for (auto const* const identifier :
         {"posx.textfield", "posy.textfield", "posz.textfield", "weight.textfield", "weight.slider", "resetweight.button", "curveweight.button"}) {
        apply_messages(panel, identifier, Message::coaster_available_needed, Message::single_vertex_needed, Message::vertex_locked);
    }
    update_vertex_panel();
}

void Editor::update_roll_properties() {
    auto* const panel = panel_windows[3].get();
    if (!is_panel_shown(panel)) {
        return;
    }
    for (auto const* const identifier : {"angle.textfield", "xyplane.checkbox", "strict.checkbox", "nolatgforce.button", "plus45deg.button", "plus10deg.button",
                                         "plus1deg.button", "zerodeg.button", "minus1deg.button", "minus10deg.button", "minus45deg.button"}) {
        apply_messages(panel, identifier, Message::coaster_available_needed, Message::roll_point_needed);
    }
    update_roll_panel();
}

void Editor::update_parameter_properties() {
    auto* const panel = panel_windows[4].get();
    if (!is_panel_shown(panel)) {
        return;
    }
    for (auto const* const identifier : {"param.textfield", "plus90deg.button", "plus30deg.button", "plus5deg.button", "zerodeg.button", "minus5deg.button",
                                         "minus30deg.button", "minus90deg.button"}) {
        apply_messages(panel, identifier, Message::coaster_available_needed, Message::four_dimensional_parameter_point_needed);
    }
    update_parameter_panel();
}

void Editor::update_trigger_properties() {
    auto* const panel = panel_windows[5].get();
    if (!is_panel_shown(panel)) {
        return;
    }
    apply_messages(panel, "name.textfield", Message::track_trigger_point_needed);
    apply_messages(panel, "trainevent.combobox", Message::track_trigger_point_needed);
    update_trigger_panel(false);
}

void Editor::update_toolbar_menus(engine::gui::Window* toolbar) {
    apply_messages(toolbar, "gui.delete", Message::park_needed, Message::object_selected_needed);
    apply_messages(toolbar, "edit.file.save", Message::park_needed, Message::park_file_path_invalid, Message::current_park_read_only,
                   Message::park_unmodified, Message::park_read_only, Message::package_not_saveable);
    apply_messages(toolbar, "edit.file.savepackage", Message::park_needed, Message::park_read_only, Message::package_not_saveable);
    apply_messages(toolbar, "edit.file.extractpackage", Message::park_needed, Message::package_needed);
    apply_messages(toolbar, "edit.file.close", Message::park_needed, Message::park_file_path_invalid);
    apply_messages(toolbar, "edit.file.reloadpark", Message::park_needed);
    apply_messages(toolbar, "edit.scenery.reload", Message::park_needed, Message::package_not_editable, Message::scene_objects_needed);
}

void Editor::update_menu_panel() {
    if (filling_support_panels) {
        return;
    }
    auto* const toolbar = obtain_toolbar();
    if (toolbar == nullptr) {
        return;
    }
    std::string straight_text;
    engine::FilePath first_unused_path;
    engine::FilePath second_unused_path;
    auto* const park = this->park.get();
    auto park_active = false;
    Terrain* terrain = nullptr;
    auto scene_object_selected = false;
    SceneObjectInstance* single_instance = nullptr;
    if (park != nullptr) {
        park_active = !park->destroying;
        if (park_active) {
            terrain = park->terrain.get();
        }
        auto const& instances = park->scene_object_instances;
        for (auto cursor = instances.begin(); cursor != instances.end();) {
            auto* const instance = cursor->get();
            ++cursor;
            scene_object_selected = instance->pick_selected(0);
            if (scene_object_selected || cursor == instances.end()) {
                break;
            }
        }
        single_instance = single_selected_scene_object();
    }
    auto const single_instance_present = single_instance != nullptr;
    auto const package_open = park_package != nullptr;
    auto several_vertices = false;
    CountSelectedPickObjectIterator iterator;
    if (this->park != nullptr) {
        this->park->apply_visitor(PickVisitMode::every_pick, &iterator);
    }
    auto const selected_count = iterator.selected_count;
    auto const supports_present = iterator.support_count != 0;
    auto const prefab_present = iterator.prefab_count != 0;
    auto const beam_node_present = iterator.beam_node_count != 0;
    auto several_segments = false;
    FlagGuard guard(filling_menu_panel);
    NLVertex* vertex = nullptr;
    RollPoint* roll_point = nullptr;
    NL4DParameterPoint* parameter_point = nullptr;
    TrackTriggerPoint* trigger_point = nullptr;
    NLSpecialTrack* special_track = nullptr;
    Segment* segment = nullptr;
    NLSection* section = nullptr;
    CustomTrack* standard_end_vertex = nullptr;
    Support* pick_object = nullptr;
    auto wireframe_hidden = false;
    auto vertex_range_selected = false;
    if (!park_active) {
        terrain_layer_index = -1;
    } else {
        if (terrain != nullptr) {
            auto const last_layer = terrain->layer_count - 1;
            auto const current_layer = terrain_layer_index;
            auto const clamped_layer = current_layer < last_layer ? current_layer : last_layer;
            terrain_layer_index = current_layer > 0 ? clamped_layer : 0;
        } else {
            terrain_layer_index = -1;
        }
        auto* const coaster = this->coaster.get();
        if (static_cast<std::int32_t>(this->park->coasters.size()) >= 1 && coaster != nullptr) {
            roll_point = coaster->selected_roll_point(nullptr);
            parameter_point = coaster->selected_four_dimensional_parameter_point(nullptr);
            trigger_point = coaster->selected_track_trigger_point(nullptr);
            vertex = coaster->selected_vertex(&several_vertices);
            special_track = coaster->selected_special_track(nullptr);
            segment = coaster->selected_segment(&several_segments);
            section = coaster->selected_segment_section();
            wireframe_hidden = coaster->hide_wireframe;
            if (several_vertices) {
                std::int32_t track_index;
                std::int32_t first_selected_vertex;
                std::int32_t last_selected_vertex;
                vertex_range_selected = coaster->selected_vertex_range(&track_index, &first_selected_vertex, &last_selected_vertex);
            }
            standard_end_vertex = coaster->selected_standard_track_end_vertex();
            pick_object = coaster->selected_pick_object().object;
        }
    }
    auto* const scene_object = single_instance != nullptr ? single_instance->scene_object.get() : nullptr;
    auto const set = [this](Message index, std::uint8_t value) { message(index).satisfied = value; };
    set(Message::not_implemented, 0);
    set(Message::park_needed, park_active);
    set(Message::park_file_path_invalid, park_active && !this->park->park_file().text.empty());
    set(Message::current_park_read_only, park_active && !this->park->read_only);
    set(Message::park_unmodified, is_park_modified());
    set(Message::park_read_only, park_active && !this->park->read_only);
    set(Message::package_not_editable, !package_open);
    set(Message::package_needed, package_open);
    set(Message::scene_objects_needed, scene_object_selected);
    set(Message::single_scene_object_needed, single_instance_present);
    if (scene_object != nullptr) {
        auto const flags = scene_object->data.flags;
        auto const scalable = (flags & scene_object_flags::ALLOW_SCALE) != 0;
        set(Message::scale_not_editable, scalable);
        set(Message::uniform_scale_active, scalable && !has_flag(single_instance->flags, SceneObjectInstanceFlag::keep_uniform_scale));
        set(Message::uniform_scale_forced, scalable && (flags & scene_object_flags::FORCE_UNIFORM_SCALE) == 0);
        set(Message::rotation_not_editable, (flags & scene_object_flags::ALLOW_ROTATION) != 0);
    } else {
        set(Message::scale_not_editable, 0);
        set(Message::uniform_scale_active, 0);
        set(Message::uniform_scale_forced, 0);
        set(Message::rotation_not_editable, 0);
    }
    set(Message::scene_object_not_chosen, !scenery_path.text.empty());
    set(Message::package_not_saveable, !package_open);
    if (park_active) {
        set(Message::coaster_available_needed, static_cast<std::int32_t>(this->park->coasters.size()) > 0);
        set(Message::coaster_selected_needed, coaster != nullptr);
        if (coaster != nullptr) {
            set(Message::coaster_freeze_needed, coaster->frozen);
            set(Message::coaster_unfreeze_needed, !coaster->frozen);
        } else {
            set(Message::coaster_freeze_needed, 0);
            set(Message::coaster_unfreeze_needed, 0);
        }
    } else {
        set(Message::coaster_available_needed, 0);
        set(Message::coaster_selected_needed, 0);
        set(Message::coaster_freeze_needed, 0);
        set(Message::coaster_unfreeze_needed, 0);
    }
    set(Message::single_vertex_needed, vertex != nullptr);
    set(Message::vertex_series_needed, vertex != nullptr || several_vertices);
    if (vertex != nullptr) {
        auto* const owner_track = vertex->owner_track;
        set(Message::vertex_not_restrictable, owner_track->is_free_vertex(owner_track->vertex_index(vertex)));
    } else {
        set(Message::vertex_not_restrictable, 0);
    }
    set(Message::vertices_needed, vertex_range_selected);
    set(Message::vertex_locked, vertex != nullptr && !vertex->locked);
    set(Message::roll_point_needed, roll_point != nullptr);
    set(Message::four_dimensional_parameter_point_needed, parameter_point != nullptr);
    set(Message::track_trigger_point_needed, trigger_point != nullptr);
    set(Message::two_track_ends_needed, coaster != nullptr && coaster->selected_connection_vertices(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr));
    set(Message::vertex_selected_needed, vertex_selection_available());
    if (coaster != nullptr) {
        std::int32_t track_index;
        std::int32_t first_vertex;
        std::int32_t last_vertex;
        set(Message::vertex_series_selected_needed, coaster->selected_vertex_series(&track_index, &first_vertex, &last_vertex));
    } else {
        set(Message::vertex_series_selected_needed, 0);
    }
    auto const* const active_view = hover_view != nullptr ? hover_view->active_view : nullptr;
    if (active_view != nullptr) {
        set(Message::orthogonal_view_needed, active_view->orthogonal);
        set(Message::perspective_view_needed, !active_view->orthogonal && dynamic_cast<EditorTrackCommonView const*>(active_view) == nullptr);
    } else {
        set(Message::orthogonal_view_needed, 0);
        set(Message::perspective_view_needed, 0);
    }
    set(Message::special_track_type_needed, chosen_special_track_type != SpecialTrackType::none);
    set(Message::special_track_selected_needed, special_track != nullptr);
    set(Message::object_selected_needed, selected_count != 0);
    set(Message::segment_needed, segment != nullptr || several_segments);
    set(Message::segment_section_needed, section != nullptr);
    if (section != nullptr) {
        set(Message::section_type_not_changeable, section->type_changeable);
        set(Message::section_without_settings, section->has_devices());
    } else {
        set(Message::section_type_not_changeable, 0);
        set(Message::section_without_settings, 0);
    }
    set(Message::terrain_needed, park_active && terrain != nullptr);
    set(Message::background_not_generated, park_active && this->park->environment->generated_background != 0);
    set(Message::standard_track_end_needed, standard_end_vertex != nullptr);
    set(Message::support_prefab_not_chosen, chosen_support_prefab != nullptr);
    if (path_list != nullptr) {
        auto const has_free_paths = path_list->has_free_paths(coaster.get());
        set(Message::clipboard_empty, has_free_paths);
        set(Message::clipboard_empty_second, has_free_paths || (path_list != nullptr && path_list->has_connected_paths(coaster.get())));
    } else {
        set(Message::clipboard_empty, 0);
        set(Message::clipboard_empty_second, 0);
    }
    set(Message::support_prefab_needed, prefab_present);
    set(Message::supports_needed, supports_present);
    set(Message::beam_node_needed, beam_node_present);
    apply_messages(toolbar, "edit.tab.coaster", Message::park_needed, Message::package_not_editable);
    apply_messages(toolbar, "edit.tab.terrain", Message::park_needed, Message::package_not_editable);
    apply_messages(toolbar, "edit.tab.scenery", Message::park_needed, Message::package_not_editable);
    auto* const side_window = obtain_side_window();
    apply_tool_window_messages(toolbar);
    if (side_window != nullptr) {
        apply_tool_window_messages(side_window);
        for (auto const tool : editor_tool_modes) {
            auto const names = tool_names(tool);
            if (names.name != nullptr && names.name[0] != '\0') {
                side_window->set_view_boolean(names.name, tool == tool_mode);
            }
        }
    }
    for (auto const tool : editor_tool_modes) {
        auto const names = tool_names(tool);
        if (names.name != nullptr && names.name[0] != '\0') {
            auto object = toolbar->find_object(names.name);
            auto* const item = object.get() != nullptr ? dynamic_cast<engine::gui::MenuItem*>(object.get()) : nullptr;
            if (item != nullptr) {
                item->checked = tool == tool_mode && item->enabled;
            }
        }
    }
    update_side_window(wireframe_hidden, straight_text);
    update_scenery_object_properties();
    if (panel_windows[1] != nullptr) {
        update_scenery_tree_panel();
    }
    update_vertex_properties();
    update_roll_properties();
    if (is_panel_shown(panel_windows[9].get())) {
        update_support_settings_panel();
    }
    if (is_panel_shown(panel_windows[10].get())) {
        update_free_node_panel();
    }
    if (is_panel_shown(panel_windows[11].get())) {
        update_support_panel();
    }
    update_parameter_properties();
    update_trigger_properties();
    update_toolbar_menus(toolbar);
    update_mode_hint(every_mode_hint, selected_count, true, section, true, segment, true, pick_object);
    update_undo_redo_menu();
    update_copy_paste_menu(scene_object_selected, message(Message::supports_needed).satisfied);
}
}
