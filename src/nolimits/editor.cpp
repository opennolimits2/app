#include "nolimits/editor.hpp"

#include "engine/allege.hpp"
#include "engine/bitmap.hpp"
#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/bounding_volume.hpp"
#include "engine/collada_timer.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/engine_initialization.hpp"
#include "engine/error_object.hpp"
#include "engine/face_list.hpp"
#include "engine/fatal_error.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/frame_buffer.hpp"
#include "engine/frustum.hpp"
#include "engine/frustum_intersection_object.hpp"
#include "engine/frustum_query.hpp"
#include "engine/game_object.hpp"
#include "engine/get_vertex_pos_at.hpp"
#include "engine/graph_tools.hpp"
#include "engine/gui/border_view.hpp"
#include "engine/gui/button_view.hpp"
#include "engine/gui/check_box_view.hpp"
#include "engine/gui/color_field_view.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_button_view.hpp"
#include "engine/gui/gui_combo_box_view.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_event_callback.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/gui/gui_menu_item_icons.hpp"
#include "engine/gui/gui_menu_view.hpp"
#include "engine/gui/gui_message_dialog.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_pointer_state.hpp"
#include "engine/gui/gui_pop_up_menu.hpp"
#include "engine/gui/gui_rect_element_object.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_state.hpp"
#include "engine/gui/gui_string_edit_dialog.hpp"
#include "engine/gui/gui_tree_item.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_view_creation.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/horizontal_line_view.hpp"
#include "engine/gui/image_bitmap.hpp"
#include "engine/gui/image_view.hpp"
#include "engine/gui/label_view.hpp"
#include "engine/gui/list_item.hpp"
#include "engine/gui/list_view.hpp"
#include "engine/gui/menu_bar_view.hpp"
#include "engine/gui/pop_up_menu.hpp"
#include "engine/gui/pop_up_menu_callback.hpp"
#include "engine/gui/preview_information.hpp"
#include "engine/gui/preview_loader.hpp"
#include "engine/gui/radio_button_group_view.hpp"
#include "engine/gui/scroll_view.hpp"
#include "engine/gui/slider_view.hpp"
#include "engine/gui/splitter_view.hpp"
#include "engine/gui/tab_view.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/gui/tool_button_view.hpp"
#include "engine/gui/tree_item.hpp"
#include "engine/gui/tree_item_iterator.hpp"
#include "engine/gui/tree_item_iterator_with_function.hpp"
#include "engine/gui/tree_view.hpp"
#include "engine/intersection.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/log_function.hpp"
#include "engine/matrix.hpp"
#include "engine/nlvm/method_reference.hpp"
#include "engine/nlvm/virtual_machine.hpp"
#include "engine/nlvm/vm_state.hpp"
#include "engine/pixel_format.hpp"
#include "engine/ray.hpp"
#include "engine/ray_intersection.hpp"
#include "engine/ref_object.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/scalar_math.hpp"
#include "engine/scene_query.hpp"
#include "engine/settings_support.hpp"
#include "engine/sound_layer.hpp"
#include "engine/standard_face.hpp"
#include "engine/string_tools.hpp"
#include "engine/system.hpp"
#include "engine/text_format.hpp"
#include "engine/texture_load_options.hpp"
#include "engine/time_service.hpp"
#include "engine/vector.hpp"
#include "engine/vertex.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/altpac_dialog.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/beam_profile.hpp"
#include "nolimits/bitmap_cache.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/change_support_properties_command.hpp"
#include "nolimits/chosen_files.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_commands.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/colorable_support_component.hpp"
#include "nolimits/command.hpp"
#include "nolimits/command_receiver.hpp"
#include "nolimits/commands/add_beam_command.hpp"
#include "nolimits/commands/add_beam_node_command.hpp"
#include "nolimits/commands/add_footer_node_command.hpp"
#include "nolimits/commands/add_free_node_command.hpp"
#include "nolimits/commands/add_path_command.hpp"
#include "nolimits/commands/add_roll_point_command.hpp"
#include "nolimits/commands/add_scene_object_command.hpp"
#include "nolimits/commands/add_support_track_point_command.hpp"
#include "nolimits/commands/add_track_trigger_point_command.hpp"
#include "nolimits/commands/add_vertex_command.hpp"
#include "nolimits/commands/atomize_prefabs_command.hpp"
#include "nolimits/commands/change_path_command.hpp"
#include "nolimits/commands/change_scenery_object_properties_command.hpp"
#include "nolimits/commands/change_support_properties_command.hpp"
#include "nolimits/commands/change_support_rail_connector_command.hpp"
#include "nolimits/commands/clear_generated_supports_command.hpp"
#include "nolimits/commands/coaster_properties_command.hpp"
#include "nolimits/commands/connect_command.hpp"
#include "nolimits/commands/delete_free_node_command.hpp"
#include "nolimits/commands/delete_path_command.hpp"
#include "nolimits/commands/delete_selected_pick_objects_command.hpp"
#include "nolimits/commands/extended_modify_park_command.hpp"
#include "nolimits/commands/flatten_terrain_command.hpp"
#include "nolimits/commands/freeze_unfreeze_coaster_command.hpp"
#include "nolimits/commands/generate_final_wooden_supports_command.hpp"
#include "nolimits/commands/import_coaster_command.hpp"
#include "nolimits/commands/make_straight_command.hpp"
#include "nolimits/commands/modify_selected_pick_objects_command.hpp"
#include "nolimits/commands/new_coaster_command.hpp"
#include "nolimits/commands/park_command_with_index.hpp"
#include "nolimits/commands/park_set_initial_pos_command.hpp"
#include "nolimits/commands/park_set_initial_view_command.hpp"
#include "nolimits/commands/park_settings_command.hpp"
#include "nolimits/commands/rotate_selected_pick_objects_command.hpp"
#include "nolimits/commands/section_type_change_command.hpp"
#include "nolimits/commands/segment_settings_command.hpp"
#include "nolimits/commands/smooth_terrain_command.hpp"
#include "nolimits/commands/special_track_properties_command.hpp"
#include "nolimits/commands/splitup_custom_track_command.hpp"
#include "nolimits/commands/splitup_plug_socket_command.hpp"
#include "nolimits/commands/support_beam_nodes_to_free_nodes_command.hpp"
#include "nolimits/commands/terrain_autopaint_command.hpp"
#include "nolimits/commands/terrain_generate_command.hpp"
#include "nolimits/commands/terrain_import_command.hpp"
#include "nolimits/commands/terrain_set_height_command.hpp"
#include "nolimits/commands/terrain_settings_command.hpp"
#include "nolimits/commands/transform_coaster_command.hpp"
#include "nolimits/commands/vertex_properties_command.hpp"
#include "nolimits/common_view.hpp"
#include "nolimits/average_position_selected_pick_object_iterator.hpp"
#include "nolimits/count_selected_pick_object_iterator.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/edit_object.hpp"
#include "nolimits/edit_object_group.hpp"
#include "nolimits/edit_view.hpp"
#include "nolimits/edit_view_content.hpp"
#include "nolimits/edit_view_draw_options.hpp"
#include "nolimits/edit_view_input.hpp"
#include "nolimits/editor_base_new_dialog.hpp"
#include "nolimits/editor_coaster_transform.hpp"
#include "nolimits/editor_command_actions.hpp"
#include "nolimits/editor_commands.hpp"
#include "nolimits/editor_construction.hpp"
#include "nolimits/editor_element_commands.hpp"
#include "nolimits/editor_event.hpp"
#include "nolimits/editor_gizmo_library.hpp"
#include "nolimits/editor_import_coaster.hpp"
#include "nolimits/editor_import_export_commands.hpp"
#include "nolimits/editor_menu.hpp"
#include "nolimits/editor_message_index.hpp"
#include "nolimits/editor_panel_guards.hpp"
#include "nolimits/editor_park_actions.hpp"
#include "nolimits/editor_path_list.hpp"
#include "nolimits/editor_perspective_common_view.hpp"
#include "nolimits/editor_pick_position.hpp"
#include "nolimits/editor_pick_region.hpp"
#include "nolimits/editor_plugin.hpp"
#include "nolimits/editor_preferences_dialog.hpp"
#include "nolimits/editor_profile_index.hpp"
#include "nolimits/editor_scenery_commands.hpp"
#include "nolimits/editor_scenery_tree_data.hpp"
#include "nolimits/editor_select_path_game_objects_in_tree_visitor.hpp"
#include "nolimits/editor_select_pick_objects_in_post_array_visitor.hpp"
#include "nolimits/editor_select_pick_objects_in_tree_visitor.hpp"
#include "nolimits/editor_selection_rectangle.hpp"
#include "nolimits/editor_snap.hpp"
#include "nolimits/editor_support_panels.hpp"
#include "nolimits/editor_supports_import.hpp"
#include "nolimits/editor_terrain_actions.hpp"
#include "nolimits/editor_tool_icon.hpp"
#include "nolimits/editor_tool_input.hpp"
#include "nolimits/editor_tool_mode.hpp"
#include "nolimits/editor_tool_table.hpp"
#include "nolimits/editor_track_panels.hpp"
#include "nolimits/editor_view_render.hpp"
#include "nolimits/editor_views.hpp"
#include "nolimits/editor_window_helpers.hpp"
#include "nolimits/editor_window_slot_owner.hpp"
#include "nolimits/element_browser.hpp"
#include "nolimits/element_save_dialog.hpp"
#include "nolimits/entity_name_paths.hpp"
#include "nolimits/environment.hpp"
#include "nolimits/environment_editor_dialog.hpp"
#include "nolimits/extract_package_dialog.hpp"
#include "nolimits/force_vector_designer_dialog.hpp"
#include "nolimits/formula_element_dialog.hpp"
#include "nolimits/import_coaster_dialog.hpp"
#include "nolimits/import_coaster_entry_less.hpp"
#include "nolimits/input_block_scope.hpp"
#include "nolimits/int_as_ref_object.hpp"
#include "nolimits/joined_text.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/menu_shortcuts.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/nl2mat_editor_window.hpp"
#include "nolimits/nl4d_parameter_point.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/no_limits2_element.hpp"
#include "nolimits/package_builder_reference.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_browser.hpp"
#include "nolimits/park_commands.hpp"
#include "nolimits/park_loading.hpp"
#include "nolimits/park_overlay_panel.hpp"
#include "nolimits/park_package.hpp"
#include "nolimits/park_preview_loader.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/path_outlines.hpp"
#include "nolimits/path_texture_selection.hpp"
#include "nolimits/paths.hpp"
#include "nolimits/pick_object.hpp"
#include "nolimits/pick_object_iterator.hpp"
#include "nolimits/play.hpp"
#include "nolimits/play_frame.hpp"
#include "nolimits/play_lifecycle.hpp"
#include "nolimits/play_view.hpp"
#include "nolimits/play_view_controller.hpp"
#include "nolimits/query_single_selected_pick_object_iterator.hpp"
#include "nolimits/rail_connector_size_option.hpp"
#include "nolimits/rail_connector_size_options.hpp"
#include "nolimits/render_scene.hpp"
#include "nolimits/ride.hpp"
#include "nolimits/roll_point.hpp"
#include "nolimits/save_package_additional_files_dialog.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_data.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/scene_object_instance_arguments.hpp"
#include "nolimits/scene_object_instance_change.hpp"
#include "nolimits/scene_object_memento.hpp"
#include "nolimits/scenery_preview_loader.hpp"
#include "nolimits/script_browser.hpp"
#include "nolimits/script_runner.hpp"
#include "nolimits/script_value_storage.hpp"
#include "nolimits/section.hpp"
#include "nolimits/segment_settings_dialog.hpp"
#include "nolimits/select_multiple_scene_object_instances_pick_object.hpp"
#include "nolimits/set_terrain_height_dialog.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_connection.hpp"
#include "nolimits/step_coord.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_beams_build.hpp"
#include "nolimits/support_flags.hpp"
#include "nolimits/support_handle.hpp"
#include "nolimits/support_prefab.hpp"
#include "nolimits/support_prefab_preview_loader.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/support_template.hpp"
#include "nolimits/support_template_or_prefab.hpp"
#include "nolimits/support_template_parameter.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/terrain_commands.hpp"
#include "nolimits/terrain_from_scenery_dialog.hpp"
#include "nolimits/terrain_generate_dialog.hpp"
#include "nolimits/terrain_vertex.hpp"
#include "nolimits/texture_browser.hpp"
#include "nolimits/track_pick_object.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_trigger_point.hpp"
#include "nolimits/track_vertex.hpp"
#include "nolimits/tree_tool_window.hpp"
#include "nolimits/unit_system.hpp"
#include "nolimits/unit_system_calls.hpp"
#include "nolimits/vector_tolerance.hpp"
#include "nolimits/version.hpp"
#include "nolimits/view_origin.hpp"
#include "nolimits/wait_cursor_scope.hpp"
#include "nolimits/wooden_supports_generator_dialog.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
std::int32_t input_block_depth = 0;
constexpr std::uint16_t overlay_always_flag = 0x1;
constexpr std::uint16_t overlay_marked_flag = 0x20;
constexpr std::uint32_t IDLE_CHECK_LIMIT = 0x270;
constexpr std::int32_t mouse_button_secondary = 2;
constexpr std::int32_t mouse_button_primary = 1;
constexpr std::uint32_t coaster_edit_flags = 0x2000;
constexpr std::int32_t first_modifier_key = 0x80;
constexpr std::int32_t MODIFIER_KEY_COUNT = 9;

}

bool input_blocked() {
    return std::atomic_ref{input_block_depth}.load(std::memory_order_acquire) > 0;
}

void enter_input_block() {
    std::atomic_ref{input_block_depth}.fetch_add(1, std::memory_order_acq_rel);
}

void leave_input_block() {
    std::atomic_ref{input_block_depth}.fetch_add(-1, std::memory_order_acq_rel);
}

void Editor::reset_state() {
    selection_rectangle = {};
    tool_drag_active = false;
    hovered_pick_object = nullptr;
    pick_move_type = PickMoveType::none;
    drag_plane = {};
    first_buffer_corner = {};
    drag_pivot = {};
    drag_start_point = {};
    beam_start_handle.reset();
    hovered_pick_description.clear();
    first_vertex = {.x = -1, .z = -1};
    terrain_modify_last_y = 0;
    terrain_marker_value = false;
    terrain_marker_pressed = false;
    second_vertex = {.x = -1, .z = -1};
    terrain_layer_index = -1;
    coaster.reset();
    for (auto& reference : pending_commands) {
        reference.reset();
    }
    pick_hint = {};
    second_buffer_corner = {};
    selected_pick_object.reset();
    selected_pick_index = -1;
}

void Editor::release_edit_objects() {
    constexpr std::array<std::size_t, 7> RELEASE_ORDER = {2, 3, 4, 0, 1, 5, 6};
    for (auto const index : RELEASE_ORDER) {
        if (auto* const object = edit_objects[index].get(); object != nullptr) {
            object->release_draw_objects(false);
        }
    }
}

void Editor::attach_park(Park* park) {
    if (this->park.get() == park) {
        return;
    }
    if (this->park != nullptr) {
        detach_park();
    }
    if (this->park.get() != park) {
        this->park = engine::IntrusivePointer<Park>::retained(park);
    }
    auto& read_only_notice = message(EditorMessageIndex::park_read_only);
    read_only_notice.text.assign("The park file is an internal or read-only file and cannot be modified and saved");
    if (park != nullptr) {
        park->paths->clear_selection();
        park->add_observer(this);
        if (park->read_only) {
            auto const& path = park->park_file();
            if (path.text.c_str()[0] == '/' || path.protocol_separator() == -1) {
                read_only_notice.text.assign("The park file is 'Read Only' and cannot be modified and saved");
            } else {
                read_only_notice.text.assign("The park file is an internal 'Read Only' file and cannot be modified and saved");
            }
        }
    }
    load_texture_lists();
}

void Editor::detach_park() {
    reset_state();
    active_edit_view.reset();
    if (park != nullptr) {
        path_list.reset();
        auto* const park = this->park.get();
        for (auto const& coaster : park->coasters) {
            if (coaster->hide_wireframe) {
                coaster->refresh_intern();
            }
        }
        chosen_support_prefab = nullptr;
        support_prefab_path.clear();
        park->release_coaster_references();
        park->remove_observer(this);
        this->park.reset();
    }
    if (overlay_panel != nullptr) {
        overlay_panel->remember_rect("6929a176-a5f3-4627-9c52-4659484bf5ec");
        overlay_panel.reset();
    }
    release_edit_objects();
}

bool Editor::select_park_coaster() {
    auto* const park = this->park.get();
    if (park == nullptr) {
        return false;
    }
    auto const index = park->selected_coaster_index;
    engine::IntrusivePointer<NLCoaster> coaster;
    auto found = false;
    if (index >= 0 && index < static_cast<std::int32_t>(park->coasters.size())) {
        coaster = park->retain_coaster(index);
        found = true;
    }
    set_coaster(coaster.get());
    return found;
}

bool Editor::set_coaster(NLCoaster* coaster) {
    auto* const previous = this->coaster.get();
    if (previous == coaster) {
        return false;
    }
    if (previous != nullptr) {
        previous->clear_editor_selection();
    }
    if (this->coaster.get() != coaster) {
        this->coaster = engine::IntrusivePointer<NLCoaster>::retained(coaster);
    }
    if (coaster != nullptr) {
        auto flags = coaster_edit_flags;
        coaster->add_changes(flags);
        if (this->coaster->frozen) {
            set_tool_mode(EditorToolMode::select_modify);
        }
    }
    refresh_first_pending = true;
    obtain_views()->refresh_views();
    refresh_menu_pending = true;
    redraw_pending = 1;
    refresh_panels();
    return previous != coaster;
}

void Editor::finish_park_load() {
    if (!is_park_modified()) {
        if (!select_park_coaster()) {
            refresh_first_pending = true;
        }
    } else {
        clear_park_modified();
        refresh_menu_pending = true;
        refresh_panels();
        if (!select_park_coaster()) {
            refresh_first_pending = true;
        }
    }
    if (park != nullptr) {
        park->prepare_for_play();
        Main::instance()->redraw_requested = 1;
    }
    obtain_views()->refresh_views();
    refresh_menu_pending = true;
    redraw_pending = 1;
    refresh_panels();
}

void Editor::place_cameras(engine::Vector3<float> const* position, engine::Vector3<float> const* direction, engine::Vector3<float> const* up) {
    auto* const views = obtain_views();
    for (auto const& view : views->views) {
        if (view == nullptr) {
            continue;
        }
        view->active_view->place_camera(position, direction, up);
        view->refresh_layout();
    }
    engine::Renderer::trigger_pending_frame();
    last_refresh_milliseconds = static_cast<std::uint32_t>(engine::System::milliseconds());
    redraw_pending = 0;
}

bool Editor::confirm_close(engine::JobState* job) {
    auto* const park = this->park.get();
    if (park == nullptr || !is_park_modified() || park->park_file().text.empty()) {
        return true;
    }
    if (park->read_only) {
        if (is_park_modified()) {
            clear_park_modified();
            refresh_menu_pending = true;
            refresh_panels();
        }
        return true;
    }
    auto const buttons = engine::gui::MessageDialogFlag::yes_no_cancel | engine::gui::MessageDialogFlag::question_icon;
    auto const answer = engine::gui::MessageDialog::show_modal(application_name, "Save changes of current project?", &buttons);
    if (answer == engine::gui::DialogResult::answered_yes) {
        WaitCursorScope const wait_cursor(engine::gui::is_initialized());
        if (save_editor_park(job, park, true)) {
            show_save_notice();
        }
    }
    return answer != engine::gui::DialogResult::cancelled;
}

bool Editor::query_close() {
    engine::JobState job;
    auto const may_close = confirm_close(&job);
    engine::show_job_messages(&job, 10);
    return may_close;
}

void editor_layout_changed(Editor* editor) {
    editor->layout_windows();
    editor->obtain_views()->refresh_views();
    editor->redraw_pending = 1;
    editor->refresh_panels();
}

void Editor::refresh_panels() {
    engine::JobState job;
    if (refresh_menu_pending) {
        refresh_menu_pending = false;
        update_menu_panel();
    }
    if (refresh_first_pending) {
        refresh_first_pending = false;
        update_first_panel();
    }
    if (refresh_view_pending) {
        refresh_view_pending = false;
        update_view_panel(&job);
    }
    if (refresh_second_pending) {
        refresh_second_pending = false;
        update_second_panel();
    }
    if (refresh_third_pending) {
        refresh_third_pending = false;
        update_third_panel();
    }
    if (redraw_pending) {
        redraw_pending = 0;
        engine::Renderer::trigger_pending_frame();
        last_refresh_milliseconds = static_cast<std::uint32_t>(engine::System::milliseconds());
    }
}

void Editor::refresh_for_coaster(NLCoaster* coaster) {
    if (this->coaster.get() != coaster) {
        return;
    }
    for (auto* const edit_object : {edit_objects[2].get(), edit_objects[3].get(), edit_objects[4].get()}) {
        if (edit_object != nullptr) {
            edit_object->release_draw_objects(false);
        }
    }
}

void Editor::update_idle(std::uint32_t time) {
    if (((time - last_refresh_milliseconds) >> 4) > IDLE_CHECK_LIMIT) {
        return;
    }
    if (engine::Renderer::instance()->get_boolean(engine::RendererBoolean::apple_vendor)) {
        return;
    }
    engine::Renderer::trigger_pending_frame();
}

void Editor::key_event(std::int32_t key, std::int32_t, std::int32_t action) {
    if (action != 0) {
        return;
    }
    auto const index = static_cast<std::uint32_t>(key - first_modifier_key);
    if (index >= static_cast<std::uint32_t>(MODIFIER_KEY_COUNT)) {
        return;
    }
    switch (index) {
    case 0:
        slow_view_movement = false;
        return;
    case 1:
        alternate_view_movement = false;
        return;
    case 2:
        fast_view_movement = false;
        return;
    case 7:
    case 8:
        view_movement_input().y = 0;
        return;
    default:
        return;
    }
}

void Editor::mouse_click(std::int32_t button, std::int32_t pressed, engine::gui::Point const* position) {
    if (mouse_look_camera == nullptr) {
        gui_mouse_click(button, pressed, position);
        return;
    }
    if (input_blocked()) {
        return;
    }
    auto const modifier_down = engine::is_key_pressed(engine::KeyCode::alt);
    if (pressed != 1) {
        return;
    }
    if (button != mouse_button_secondary && (button != mouse_button_primary || !modifier_down)) {
        return;
    }
    set_cursor_hidden(false);
    mouse_look_camera = nullptr;
    mouse_look_view.reset();
    mouse_look_flag = false;
}

Park* Editor::current_park() {
    auto* const editor = editor_instance.get();
    if (editor == nullptr) {
        return nullptr;
    }
    return editor->park.get();
}

Terrain* Editor::current_terrain() {
    auto const* const editor = editor_instance.get();
    if (editor == nullptr || editor->park == nullptr) {
        return nullptr;
    }
    return editor->park->terrain.get();
}

void Editor::mouse_move(engine::gui::Point const* position) {
    vertex_preview_shown = false;
    if (mouse_look_camera == nullptr) {
        gui_mouse_move_event(position);
        if (vertex_preview_shown) {
            return;
        }
    }
    vertex_tool_vertex_index = -1;
    vertex_tool_track_index = -1;
    vertex_tool_special_track_hovered = false;
    vertex_preview_shown = false;
    auto* const object = hover_edit_object.get();
    if (object == nullptr || !object->has_draw_content()) {
        return;
    }
    object->release_draw_objects(false);
    obtain_views()->refresh_views();
    redraw_pending = 1;
    refresh_panels();
}

void editor_relative_mouse_move(Editor* editor, engine::gui::Point const* motion) {
    if (input_blocked() || editor->mouse_look_camera == nullptr || (motion->x | motion->y) == 0) {
        return;
    }
    auto const factor = settings()->mouse_sensitivity_factor();
    auto const yaw_delta = factor * static_cast<float>(motion->x);
    auto const pitch_delta = factor * static_cast<float>(motion->y);
    auto const inverted_pitch_delta = -(factor * static_cast<float>(motion->y));
    editor->mouse_look_camera->rotate(yaw_delta, settings()->mouse_invert_y == 0 ? pitch_delta : inverted_pitch_delta);
    editor->mouse_look_view->invalidate_content();
    editor->redraw_pending = 1;
    editor->refresh_panels();
}

void Editor::layout_windows() {
    auto const screen = *engine::gui::screen_size();
    auto* const toolbar = obtain_toolbar();
    auto* const views = obtain_views();
    auto* const status = obtain_status_window();
    auto const status_height = status->rect.height;
    auto const toolbar_height = toolbar->rect.height;
    auto const side_width = engine::gui::scaled(0xa0);
    auto* const side = active_side_window;
    auto const side_height = screen.height - (status_height + toolbar_height);
    if (side != nullptr) {
        side->set_frame(0, toolbar_height, side_width, side_height);
    }
    toolbar->set_frame(0, 0, screen.width, toolbar_height);
    views->set_frame(side_width, toolbar_height, screen.width - side_width, side_height);
    status->set_frame(0, screen.height - status_height, screen.width, status_height);
}

void Editor::recreate_windows() {
    auto const tab_index = obtain_toolbar()->find_tab_view("edit.tab.tabview")->integer_value();
    active_side_window = nullptr;
    side_window_kind = EditorSideWindowKind::none;
    for (auto* window : {&park_side_window, &coaster_window, &track_window, &element_window, &supports_window, &terrain_window, &scenery_window,
                         &import_export_window, &paths_window, &scripting_window, &toolbar_window, &status_window}) {
        window->reset();
    }
    for (auto& window : panel_windows) {
        window.reset();
    }
    for (auto& window : terrain_dialogs) {
        window.reset();
    }
    for (auto const& view : obtain_views()->views) {
        view->layout_controls();
    }
    auto* const toolbar = obtain_toolbar();
    auto tab_view = toolbar->find_tab_view("edit.tab.tabview");
    tab_view->select_tab(tab_index);
    show_tab_by_identifier(tab_view->child_view_at(tab_index)->identifier);
    toolbar->show();
    obtain_status_window()->show();
}

void Editor::initialize(engine::JobState* job, Park* park) {
    engine::engine_time().mode = engine::TimeServiceMode::editor;
    if (park != nullptr) {
        attach_park(park);
    }
    active_edit_view.reset();
    reset_state();
    update_first_panel();
    refresh_first_pending = false;
    update_view_panel(job);
    refresh_view_pending = false;
    update_second_panel();
    refresh_second_pending = false;
    update_third_panel();
    refresh_third_pending = false;
    auto* const toolbar = obtain_toolbar();
    auto* const views = obtain_views();
    auto* const status = obtain_status_window();
    for (std::size_t index = 0; index < views->views.size(); ++index) {
        auto const& configuration = settings()->edit_views[index];
        views->views[index]->set_field_of_view(configuration.field_of_view_y);
        EditorViewMode mode;
        mode.grid = static_cast<std::uint8_t>(configuration.grid);
        mode.snap = configuration.snap;
        mode.local = configuration.local;
        mode.spline_view_mode = configuration.spline_view_mode;
        mode.mode = configuration.mode;
        configure_view(static_cast<std::int32_t>(index), 0, &mode, &configuration.draw, 0);
    }
    finish_construction();
    auto* const side = create_park_side_window();
    active_side_window = side;
    side->show();
    side_window_kind = EditorSideWindowKind::park;
    layout_windows();
    obtain_views()->refresh_views();
    refresh_menu_pending = true;
    redraw_pending = 1;
    refresh_panels();
    create_menu();
    views->show();
    toolbar->show();
    status->show();
    views->refresh_views();
    engine::Renderer::trigger_pending_frame();
    last_refresh_milliseconds = static_cast<std::uint32_t>(engine::System::milliseconds());
    redraw_pending = 0;
    select_park_coaster();
    if (park != nullptr) {
        update_park_start_view(park);
    }
}

void Editor::prepare_render(engine::RendererContext* context) {
    auto const dialog_open = engine::gui::GuiState::instance()->has_dialog_window();
    auto* const mouse_look_view = this->mouse_look_view.get();
    auto* target = mouse_look_view;
    if (target == nullptr) {
        target = hover_view;
        if (target == nullptr) {
            target = obtain_views()->views[0].get();
        }
    }
    auto const mouse_looking = mouse_look_view != nullptr;
    if (!dialog_open && target != nullptr) {
        auto* const focus = engine::gui::focus_view();
        auto const hit = focus == nullptr || focus == target || target->content_view.get() == focus;
        if (hit) {
            context->finish_frame();
            auto const* current_settings = settings();
            if (current_settings->limit_frame_rate) {
                TimeStatistics::instance()->limit_frame_rate(current_settings->limit_frame_rate_fps);
            }
            auto* const service = &engine::engine_time();
            if (!mouse_look_flag) {
                service->reset_samples();
            }
            service->update(0.0, false, false, false);
            auto const frame_seconds = static_cast<float>(service->frame_duration);
            auto const moved = target->active_view->move(frame_seconds, mouse_looking);
            if (moved) {
                mouse_look_flag = true;
                target->invalidate_content();
                redraw_pending = 1;
                if (active_edit_view.get() != target) {
                    active_edit_view =engine::IntrusivePointer<engine::RefObject>::retained(target);
                }
                refresh_panels();
            } else {
                mouse_look_flag = false;
            }
        }
    }
    auto const listener_orientation = engine::Matrix4x3rm<float>::identity();
    auto* const layer = engine::SoundLayer::instance();
    if (layer == nullptr) {
        return;
    }
    engine::SoundLayer* lock = nullptr;
    try {
        layer->set_listener(lock, listener_orientation, {}, {});
    } catch (...) {
        if (lock != nullptr) {
            lock->unlock();
        }
        throw;
    }
    if (lock != nullptr) {
        lock->unlock();
    }
}

void Editor::render_overlay(engine::RendererContext* context, engine::ViewState*) {
    auto* const park = this->park.get();
    if (park == nullptr) {
        return;
    }
    auto* const terrain = park->terrain.get();
    if (terrain == nullptr || overlay_shader == nullptr) {
        return;
    }
    auto const mode = tool_mode;
    auto const paints = mode == EditorToolMode::paint_terrain_layer || mode == EditorToolMode::erase_terrain_layer;
    if (mode != EditorToolMode::set_terrain_markers && mode != EditorToolMode::modify_terrain_markers && !paints) {
        return;
    }
    auto four_selected = false;
    auto five_selected = false;
    if (first_vertex.x != -1) {
        four_selected = mode == EditorToolMode::modify_terrain_markers && first_vertex.z != -1;
        five_selected = paints && first_vertex.z != -1;
    }
    if (terrain->first_selected_vertex() == -1 && !four_selected && !five_selected) {
        return;
    }
    auto const flat_influence = paints && !terrain_auto_smooth;
    auto restore_selection = false;
    if (four_selected || five_selected) {
        if (!terrain->is_vertex_selected(&first_vertex)) {
            restore_selection = true;
            terrain->set_vertex_selected(first_vertex, true);
        }
    }
    terrain->update_selection_bounds(terrain_influence_size);
    constexpr auto draw_flags = engine::DynamicVertexFlag::position | engine::DynamicVertexFlag::packed_color;
    auto* const draw = engine::begin_dynamic_draw(context, overlay_shader.get(), &draw_flags);
    draw->begin_primitives(engine::DynamicPrimitiveType::triangles);
    auto const count_x = terrain->vertex_count_x;
    auto const count_z = terrain->vertex_count_z;
    if (count_x >= 1 && count_z >= 1) {
        for (std::int32_t z = 0; z != count_z; ++z) {
            for (std::int32_t x = 0; x != count_x; ++x) {
                draw_terrain_overlay_vertex(draw, terrain, x, z, flat_influence);
            }
        }
    }
    draw->end_primitives();
    engine::end_dynamic_draw(draw);
    if (restore_selection) {
        terrain->set_vertex_selected(first_vertex, false);
    }
}

void Editor::draw_terrain_overlay_vertex(engine::DynamicDraw* draw, Terrain* terrain, std::int32_t x, std::int32_t z, bool flat_influence) {
    auto const* const vertex = &terrain->vertices[static_cast<std::size_t>(terrain->vertex_count_z * x + z)];
    auto const flags = vertex->flags;
    std::int32_t alpha = 0xb4;
    float bias = 0.6f;
    if ((flags & overlay_always_flag) == 0) {
        if ((flags & overlay_marked_flag) == 0) {
            return;
        }
        auto const weight = terrain->modify_weight(x, z, terrain_influence_size);
        if (weight == 0.0f) {
            return;
        }
        alpha = flat_influence ? 0x50 : static_cast<std::int32_t>(weight * 70.0f + 10.0f);
        if (alpha == 0) {
            return;
        }
        bias = 0.4f;
    }
    engine::PackedColor color = {.channels = 0xffffffff};
    auto const manual_layers = static_cast<std::uint32_t>(vertex->manual_layer_flags);
    if (terrain_layer_index != -1 && manual_layers != 0) {
        if ((manual_layers & (1u << terrain_layer_index)) != 0) {
            color.channels = 0xffaaffaa;
        } else {
            for (std::int32_t layer = 0; layer < terrain->layer_count; ++layer) {
                if (((manual_layers >> layer) & 1u) != 0) {
                    color.channels = 0xffaaffff;
                    break;
                }
            }
        }
    }
    color.set_alpha(static_cast<std::uint8_t>(alpha));
    draw->packed_color = color.channels;
    draw->current_color_type = engine::VertexColorFormat::packed;
    auto const x_world = static_cast<float>(static_cast<double>(static_cast<float>(x)) * terrain->vertex_spacing - terrain->half_size_x);
    auto const z_world = static_cast<float>(static_cast<double>(static_cast<float>(z)) * terrain->vertex_spacing - terrain->half_size_z);
    auto const z_negated = -z_world;
    auto const height = terrain_height_from_stored(vertex->height);
    auto const raised = bias + height;
    auto const x_minus = x_world - bias;
    auto const x_plus = bias + x_world;
    auto const z_minus = z_negated - bias;
    auto const z_biased = bias - z_world;
    draw->vertex(x_world, raised, z_negated);
    draw->vertex(x_plus, height, z_negated);
    draw->vertex(x_world, height, z_minus);
    draw->vertex(x_world, raised, z_negated);
    draw->vertex(x_world, height, z_minus);
    draw->vertex(x_minus, height, z_negated);
    draw->vertex(x_world, raised, z_negated);
    draw->vertex(x_minus, height, z_negated);
    draw->vertex(x_world, height, z_biased);
    draw->vertex(x_world, raised, z_negated);
    draw->vertex(x_world, height, z_biased);
    draw->vertex(x_plus, height, z_negated);
}

void Editor::show_save_notice() {
    if (!is_park_modified()) {
        return;
    }
    clear_park_modified();
    refresh_menu_pending = true;
    refresh_panels();
}

void Editor::show_overlay_panel() {
    if (park == nullptr) {
        return;
    }
    if (overlay_panel == nullptr) {
        overlay_panel = engine::IntrusivePointer<ParkOverlayPanel>{new ParkOverlayPanel()};
        place_panel(overlay_panel.get(), "6929a176-a5f3-4627-9c52-4659484bf5ec", false);
    }
    if (overlay_panel->is_open()) {
        return;
    }
    overlay_panel->show();
    obtain_views()->refresh_views();
    redraw_pending = 1;
    refresh_panels();
}

void Editor::coaster_properties() {
    auto* const park = this->park.get();
    if (park == nullptr) {
        return;
    }
    if (coaster == nullptr) {
        return;
    }
    auto const coaster_index = park->coaster_index(coaster.get());
    engine::IntrusivePointer<NLCommand> const command{new CoasterPropertiesCommand(park, coaster_index, coaster->frozen)};
    commit_reference(command.get());
}

namespace {
struct SelectedConnection {
    bool found = false;
    BaseTrack* track = nullptr;
    NLSpecialTrack* special_track = nullptr;
};

bool scan_selected_connections(NLSpecialTrack* special_track, std::vector<SpecialTrackConnection> const& connections, std::int32_t* hit_index, SelectedConnection* selected) {
    auto const connection_total = static_cast<std::int32_t>(connections.size());
    if (connection_total < 1) {
        return true;
    }
    auto const total = static_cast<std::uint64_t>(static_cast<std::uint32_t>(connection_total));
    for (std::uint64_t index = 0; index != total; ++index) {
        ASSERT_VECTOR_INDEX(index, connections.size());
        auto const& connection = connections[index];
        if (!connection.connection_selected) {
            continue;
        }
        if (selected->found) {
            return false;
        }
        selected->track = connection.track;
        if (selected->track == nullptr) {
            return false;
        }
        selected->found = true;
        *hit_index = static_cast<std::int32_t>(index);
        selected->special_track = special_track;
    }
    return true;
}
}

bool Editor::vertex_selection_available() const {
    auto* const coaster = this->coaster.get();
    if (coaster == nullptr) {
        return false;
    }
    BaseTrack* found_track = nullptr;
    NLSpecialTrack* found_special_track = nullptr;
    std::int32_t found_next_index = -1;
    std::int32_t found_previous_index = -1;
    auto const custom_track_total = static_cast<std::int32_t>(coaster->custom_tracks.size());
    if (custom_track_total >= 1) {
        auto const total = static_cast<std::uint64_t>(static_cast<std::uint32_t>(custom_track_total));
        for (std::uint64_t index = 0; index != total; ++index) {
            ASSERT_VECTOR_INDEX(index, coaster->custom_tracks.size());
            auto* const track = coaster->custom_tracks[index].get();
            auto const vertex_total = static_cast<std::int32_t>(track->vertices.size());
            if (vertex_total < 1) {
                continue;
            }
            auto const last_index = static_cast<std::uint64_t>(static_cast<std::uint32_t>(vertex_total - 1));
            if (checked_vertex(track->vertices, 0)->pick_selected(0)) {
                if (found_track != nullptr) {
                    return false;
                }
                if (!track->closed_circuit) {
                    found_special_track = const_cast<NLSpecialTrack*>(track->previous_special_track);
                    if (found_special_track == nullptr) {
                        return false;
                    }
                    found_previous_index = track->previous_connection_index;
                    if (last_index == 0) {
                        found_special_track = const_cast<NLSpecialTrack*>(track->next_special_track);
                        if (found_special_track == nullptr) {
                            return false;
                        }
                        found_next_index = track->next_connection_index;
                    }
                }
                found_track = track;
            }
            auto const vertex_count = static_cast<std::uint64_t>(static_cast<std::uint32_t>(track->vertices.size()));
            for (std::uint64_t vertex_index = 1; vertex_index != vertex_count; ++vertex_index) {
                if (!checked_vertex(track->vertices, vertex_index)->pick_selected(0)) {
                    continue;
                }
                if (found_track != nullptr) {
                    return false;
                }
                found_track = track;
                if (track->closed_circuit || last_index != vertex_index) {
                    continue;
                }
                found_special_track = const_cast<NLSpecialTrack*>(track->next_special_track);
                if (found_special_track == nullptr) {
                    return false;
                }
                found_next_index = track->next_connection_index;
            }
        }
    }
    SelectedConnection selected;
    std::int32_t previous_hit = -1;
    std::int32_t next_hit = -1;
    auto const special_track_total = static_cast<std::int32_t>(coaster->special_tracks.size());
    if (special_track_total >= 1) {
        auto const total = static_cast<std::uint64_t>(static_cast<std::uint32_t>(special_track_total));
        for (std::uint64_t index = 0; index != total; ++index) {
            ASSERT_VECTOR_INDEX(index, coaster->special_tracks.size());
            auto* const special_track = coaster->special_tracks[index].get();
            if (!scan_selected_connections(special_track, special_track->previous_connections, &previous_hit, &selected)) {
                return false;
            }
            if (!scan_selected_connections(special_track, special_track->next_connections, &next_hit, &selected)) {
                return false;
            }
        }
    }
    if (next_hit != -1 && previous_hit != -1) {
        return false;
    }
    if (found_track == nullptr) {
        return next_hit != -1 || previous_hit != -1;
    }
    if (previous_hit != -1 &&
        (selected.track != found_track || selected.special_track != found_special_track || previous_hit != found_next_index)) {
        return false;
    }
    if (next_hit == -1) {
        return true;
    }
    return selected.track == found_track && selected.special_track == found_special_track && next_hit == found_previous_index;
}

namespace {
constexpr std::int32_t second_button = 2;
}

engine::IntrusivePointer<engine::gui::SystemCursor> Editor::view_cursor() {
    if (tool_mode == EditorToolMode::select_modify) {
        return {};
    }
    auto* const icon = tool_table->tools.icon_with_file(tool_mode);
    if (icon == nullptr) {
        return {};
    }
    return icon->cursor(bitmap_cache.get());
}

bool Editor::view_double_click(EditView* edit_view, std::int32_t button, engine::gui::Point const* point) {
    if (input_blocked()) {
        return false;
    }
    remember_edit_view(edit_view);
    if (mouse_look_camera != nullptr) {
        return false;
    }
    auto const option_pressed = engine::is_key_pressed(engine::KeyCode::alt);
    if (tool_mode != EditorToolMode::select_modify) {
        return false;
    }
    return view_tool_double_click(edit_view, point, button == second_button, option_pressed);
}

namespace {
constexpr std::uint32_t BEAM_NODE_LAYER_MASK = 8;
}

void Editor::add_beam_tool_moved(EditView* edit_view, engine::gui::Point const* point, bool pressed) {
    if (pressed && beam_start_handle != nullptr) {
        auto const mode = PickPositionMode::closest_object;
        auto const picked = pick_editor_position(park.get(), edit_view, &mode, &first_buffer_corner, static_cast<float>(point->x),
                                                 static_cast<float>(point->y), 0.1f);
        if (picked.hit == 0) {
            if (hover_pick_object(nullptr, -1, 0.0)) {
                edit_view->invalidate_content();
                redraw_pending = 1;
            }
            refresh_panels();
            return;
        }
        second_buffer_corner = picked.position;
        refresh_second_pending = true;
        edit_view->invalidate_content();
        redraw_pending = 1;
    }
    auto const mode = PickPositionMode::surface;
    auto const picked = pick_editor_position(park.get(), edit_view, &mode, &pick_hint, static_cast<float>(point->x),
                                             static_cast<float>(point->y), 0.0f);
    bool changed;
    if (picked.hit == 0) {
        changed = hover_pick_object(nullptr, -1, 0.0);
    } else {
        second_buffer_corner = picked.position;
        engine::FrustumQuery region;
        auto const saved_mask = edit_view->shortcut_mask;
        edit_view->shortcut_mask = BEAM_NODE_LAYER_MASK;
        bool object_found;
        auto const queried = edit_view->query_pick_region(&region, point, &object_found);
        edit_view->shortcut_mask = saved_mask;
        if (queried && region.hits_pick_object) {
            changed = hover_pick_object(static_cast<PickObject*>(region.object), region.index, region.distance);
        } else {
            changed = hover_pick_object(nullptr, -1, 0.0);
        }
    }
    if (changed) {
        edit_view->invalidate_content();
        redraw_pending = 1;
    }
    refresh_panels();
}

namespace {
constexpr auto POSITION_TOLERANCE = 0.0001;

constexpr auto RADIANS_TO_DEGREES = 0x1.ca5dc1a63c1f8p5;
}

bool Editor::matches_trigger_path(Park* park, std::string const& text) {
    std::string full;
    for (auto const& coaster : park->coasters) {
        if (coaster->name().empty()) {
            continue;
        }
        auto const track_count = static_cast<std::int32_t>(coaster->custom_tracks.size());
        if (track_count < 1) {
            continue;
        }
        for (std::int64_t track_index = 0; track_index < track_count; ++track_index) {
            ASSERT_VECTOR_INDEX(static_cast<std::uint64_t>(track_index), coaster->custom_tracks.size());
            auto* const track = coaster->custom_tracks[static_cast<std::uint64_t>(track_index)].get();
            for (auto const& point : track->track_points) {
                auto* const trigger_point = point->as_track_trigger_point();
                if (trigger_point == nullptr) {
                    continue;
                }
                auto* const trigger = trigger_point->trigger.get();
                if (trigger->name().empty()) {
                    continue;
                }
                assign_entity_path(full, coaster->name(), trigger->name());
                if (full == text) {
                    return true;
                }
            }
        }
    }
    return false;
}

bool Editor::matches_block_path(Park* park, std::string const& text) {
    std::string full;
    for (auto const& coaster : park->coasters) {
        if (coaster->name().empty()) {
            continue;
        }
        auto const node_count = static_cast<std::int32_t>(coaster->block_nodes.size());
        if (node_count < 1) {
            continue;
        }
        for (std::int64_t node_index = 0; node_index < node_count; ++node_index) {
            ASSERT_VECTOR_INDEX(static_cast<std::uint64_t>(node_index), coaster->block_nodes.size());
            auto* const node = coaster->block_nodes[static_cast<std::uint64_t>(node_index)];
            if (node == nullptr) {
                continue;
            }
            if (node->block_name()->empty()) {
                continue;
            }
            assign_entity_path(full, coaster->name(), *node->block_name());
            if (full == text) {
                return true;
            }
        }
    }
    return false;
}

bool Editor::matches_special_track_path(Park* park, std::string const& text) {
    std::string full;
    for (auto const& coaster : park->coasters) {
        if (coaster->name().empty()) {
            continue;
        }
        auto const track_count = static_cast<std::int32_t>(coaster->tracks.size());
        if (track_count < 1) {
            continue;
        }
        for (std::int64_t track_index = 0; track_index < track_count; ++track_index) {
            ASSERT_VECTOR_INDEX(static_cast<std::uint64_t>(track_index), coaster->tracks.size());
            auto const* const special_track = coaster->tracks[static_cast<std::uint64_t>(track_index)].special_track();
            if (special_track == nullptr) {
                continue;
            }
            if (special_track->name().empty()) {
                continue;
            }
            assign_entity_path(full, coaster->name(), special_track->name());
            if (full == text) {
                return true;
            }
        }
    }
    return false;
}

namespace {
bool script_parameters_differ(ScriptParameterMap const& current, ScriptParameterMap const& proposed) {
    for (auto const& [name, value] : current) {
        auto const found = proposed.find(name);
        if (found == proposed.end()) {
            return true;
        }
        if (script_parameter_values_differ(&found->second, &value)) {
            return true;
        }
    }
    return false;
}
}

void Editor::apply_instance_panel() {
    if (filling_instance_panel) {
        return;
    }
    if (park == nullptr) {
        return;
    }
    auto* const panel = panel_windows[INSTANCE_PANEL_INDEX].get();
    if (panel == nullptr) {
        return;
    }
    std::int32_t instance_index = -1;
    auto* const instance = park->single_selected_scene_object_instance(&instance_index);
    if (instance == nullptr) {
        return;
    }
    auto* const scene_object = instance->scene_object.get();
    SceneObjectInstanceChange change;
    auto const placed = instance->is_placed();
    change.placement_mode = instance->placement_mode;
    auto lock_on_terrain = false;
    auto changed = false;
    if (panel->get_view_boolean("lockonterrain.checkbox", &lock_on_terrain) && lock_on_terrain != placed) {
        change.placement_mode = lock_on_terrain ? InstancePlacementMode::on_terrain : InstancePlacementMode::free;
        changed = change.placement_mode != instance->placement_mode;
    }
    change.translation = instance->translation;
    engine::Vector3<double> original_position = {.x = static_cast<double>(change.translation.x),
                                               .y = static_cast<double>(change.translation.y),
                                               .z = static_cast<double>(change.translation.z)};
    original_position.x = current_length_to_unit(original_position.x);
    original_position.y = current_length_to_unit(original_position.y);
    original_position.z = current_length_to_unit(original_position.z);
    auto parsed_position = original_position;
    change.rotation = instance->rotation;
    engine::Vector3<double> original_rotation = {.x = static_cast<double>(change.rotation.x) * RADIANS_TO_DEGREES,
                                               .y = static_cast<double>(change.rotation.y) * RADIANS_TO_DEGREES,
                                               .z = static_cast<double>(change.rotation.z) * RADIANS_TO_DEGREES};
    auto parsed_rotation = original_rotation;
    change.scale = instance->scale;
    engine::Vector3<double> original_scale = {.x = static_cast<double>(change.scale.x), .y = static_cast<double>(change.scale.y),
                                            .z = static_cast<double>(change.scale.z)};
    auto parsed_scale = original_scale;
    if (panel->get_view_numeric("posx.textfield", &parsed_position.x) &&
        (placed || panel->get_view_numeric("posy.textfield", &parsed_position.y)) &&
        panel->get_view_numeric("posz.textfield", &parsed_position.z) &&
        !vectors_nearly_equal(&parsed_position, &original_position, POSITION_TOLERANCE)) {
        change.translation.x = static_cast<float>(unit_system().get()->length_from_unit(parsed_position.x));
        if (!placed) {
            change.translation.y = static_cast<float>(unit_system().get()->length_from_unit(parsed_position.y));
        }
        change.translation.z = static_cast<float>(unit_system().get()->length_from_unit(parsed_position.z));
        changed = true;
    }
    auto uniform_scale_toggled = false;
    if (panel->get_view_boolean("uniformscale.checkbox", &change.keep_uniform_scale)) {
        uniform_scale_toggled = change.keep_uniform_scale != has_flag(instance->flags, SceneObjectInstanceFlag::keep_uniform_scale);
        changed = uniform_scale_toggled || changed;
    }
    if (panel->get_view_numeric("scalex.textfield", &parsed_scale.x) && panel->get_view_numeric("scaley.textfield", &parsed_scale.y) &&
        panel->get_view_numeric("scalez.textfield", &parsed_scale.z)) {
        if (change.keep_uniform_scale) {
            auto const differing = parsed_scale.x != parsed_scale.y || parsed_scale.y != parsed_scale.z;
            auto const uniform = uniform_scale_toggled && differing ? (parsed_scale.x + parsed_scale.y + parsed_scale.z) / 3.0 : parsed_scale.x;
            parsed_scale = {.x = uniform, .y = uniform, .z = uniform};
        }
        if (!vectors_nearly_equal(&parsed_scale, &original_scale, POSITION_TOLERANCE)) {
            change.scale = {.x = static_cast<float>(parsed_scale.x), .y = static_cast<float>(parsed_scale.y), .z = static_cast<float>(parsed_scale.z)};
            changed = true;
        }
    }
    if (panel->get_view_numeric("rotx.textfield", &parsed_rotation.x) &&
        panel->get_view_numeric("roty.textfield", &parsed_rotation.y) &&
        panel->get_view_numeric("rotz.textfield", &parsed_rotation.z) &&
        !vectors_nearly_equal(&parsed_rotation, &original_rotation, POSITION_TOLERANCE)) {
        change.rotation = {.x = static_cast<float>(engine::radians(parsed_rotation.x)),
                           .y = static_cast<float>(engine::radians(parsed_rotation.y)),
                           .z = static_cast<float>(engine::radians(parsed_rotation.z))};
        changed = true;
    }
    if ((instance->scene_object->data.flags & scene_object_flags::world_entity) == 0 &&
        panel->get_view_string("entityname.textfield", &change.name)) {
        changed = change.name != instance_name(instance) || changed;
    }
    if (panel->get_view_boolean("dimtunnel.checkbox", &change.dims_tunnel)) {
        changed = change.dims_tunnel != has_flag(instance->flags, SceneObjectInstanceFlag::dims_in_tunnel) || changed;
    }
    if (panel->get_view_boolean("lockinstance.checkbox", &change.locked)) {
        changed = change.locked != has_flag(instance->flags, SceneObjectInstanceFlag::locked) || changed;
    }
    if (panel->get_view_boolean("hide.checkbox", &change.hidden)) {
        changed = change.hidden != has_flag(instance->flags, SceneObjectInstanceFlag::hidden) || changed;
    }
    for (std::uint32_t slot = 0; slot != change.colors.size(); ++slot) {
        auto const* const found = scene_object->data.user_color(static_cast<std::int32_t>(slot));
        if (found == nullptr) {
            continue;
        }
        auto const& definition = *found;
        std::array<char, 0x100> identifier;
        std::snprintf(identifier.data(), identifier.size(), "customcolor%d.color", static_cast<std::int32_t>(slot));
        auto& entry = change.colors[slot];
        if (panel->get_view_color(identifier.data(), &entry.color) && entry.color != definition.default_color.channels) {
            entry.enabled = true;
        }
        auto const enabled = entry.enabled;
        if (enabled != instance->user_color_enabled(slot)) {
            changed = true;
            continue;
        }
        if (!instance->user_color_enabled(slot)) {
            continue;
        }
        if (entry.color != instance->user_color(slot)) {
            changed = true;
        }
    }
    auto& parameters = scene_object->data.scripts.parameters;
    auto* const parameters_end = parameters.data() + parameters.size();
    std::int32_t parameter_index = 0;
    for (auto* parameter = parameters.data(); parameter != parameters_end; ++parameter, ++parameter_index) {
        ScriptValueStorage defaults(parameter);
        ScriptValueStorage current(parameter);
        read_script_parameter(panel, parameter_index, parameter->type, current.get());
        if (parameter->type == ScriptParameterType::separator) {
            continue;
        }
        if (script_parameter_values_differ(current.get(), defaults.get())) {
            change.script_parameters.emplace(parameter->id, *current.get());
        }
    }
    auto* const scripts = instance->scripts.get();
    if (scripts == nullptr) {
        changed = !change.script_parameters.empty() || changed;
    } else if (change.script_parameters.size() != scripts->script_parameters.size()) {
        changed = true;
    } else if (!change.script_parameters.empty() && script_parameters_differ(scripts->script_parameters, change.script_parameters)) {
        changed = true;
    }
    change.user_texture_paths.clear();
    change.user_texture_paths.resize(16);
    for (std::size_t slot = 0; slot != 16; ++slot) {
        if (instance->scene_object->data.user_texture_slots.size() <= slot) {
            continue;
        }
        std::string text;
        std::array<char, 0x100> identifier;
        std::snprintf(identifier.data(), identifier.size(), "usertex%d.textfield", static_cast<std::int32_t>(slot));
        if (panel->get_view_string(identifier.data(), &text)) {
            engine::FilePath path;
            path.set_text(text.c_str());
            {
                auto const park_path = park_file_path();
                park_path.resolve_relative(path, path);
            }
            change.user_texture_paths[slot].assign(path);
        }
    }
    auto textures_differ = false;
    for (std::uint32_t slot = 0; slot != 16; ++slot) {
        auto const* const current_path = instance->user_texture_path(slot);
        auto const& proposed_path = change.user_texture_paths[slot];
        if (current_path == nullptr) {
            if (!proposed_path.text.empty()) {
                textures_differ = true;
                break;
            }
            continue;
        }
        if (current_path->text != proposed_path.text) {
            textures_differ = true;
            break;
        }
    }
    if (!textures_differ && !changed) {
        return;
    }
    engine::JobState job;
    auto command = ChangeSceneryObjectPropertiesCommand::create(park.get(), instance_index, &change);
    execute_command(&job, command.get());
}

void Editor::path_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action) {
    if (park == nullptr || action == 0) {
        return;
    }
    if (!confirm_view_display(edit_view, EditViewLayer::paths, false)) {
        return;
    }
    auto* const paths = park->path_collection();
    auto const surface = paths->surface_at(edit_view, point);
    if (!surface) {
        return;
    }
    auto const path_index = surface->index;
    auto& selection = tool_table->texture_selection;
    auto const& data = *paths->path_data_at(path_index);
    if (tool_mode == EditorToolMode::sample_path) {
        selection.path_width = static_cast<float>(unit_system().get()->length_to_unit(static_cast<double>(data.width)));
        selection.set_end_mode(paths, data.end_mode);
        selection.select_curb_style(paths, data.curb_material_index);
        selection.select_texture(paths, data.path_material_index);
        refresh_paths_side_window();
    } else if (tool_mode == EditorToolMode::change_path) {
        if (auto command = ChangePathCommand::create(park.get(), &selection, path_index); command != nullptr) {
            commit_reference(command.get());
        }
    } else if (tool_mode == EditorToolMode::bulldoze) {
        auto command = engine::IntrusivePointer<NLCommand>{new DeletePathCommand(park.get(), &data, path_index)};
        commit_reference(command.get());
    } else {
        return;
    }
    refresh_third_pending = true;
    obtain_views()->refresh_views();
    redraw_pending = 1;
    refresh_panels();
}

void Editor::on_choose_special_track() {
    if (coaster == nullptr) {
        return;
    }
    auto menu = engine::gui::create_menu_item_menu();
    auto const original_type = chosen_special_track_type;
    auto type = original_type;
    auto const fork = menu->add_text_item("Switch Track Fork");
    fork.item->checked = original_type == SpecialTrackType::switch_track_fork;
    fork.item->action = [&type] { type = SpecialTrackType::switch_track_fork; };
    auto const merge = menu->add_text_item("Switch Track Merge");
    merge.item->checked = original_type == SpecialTrackType::switch_track_merge;
    merge.item->action = [&type] { type = SpecialTrackType::switch_track_merge; };
    auto const transfer_table = menu->add_text_item("Transfer Table");
    transfer_table.item->checked = original_type == SpecialTrackType::transfer_table;
    transfer_table.item->action = [&type] { type = SpecialTrackType::transfer_table; };
    auto const tilt_track = menu->add_text_item("Tilt Track");
    tilt_track.item->checked = original_type == SpecialTrackType::tilt_track;
    tilt_track.item->action = [&type] { type = SpecialTrackType::tilt_track; };
    engine::gui::PopUpMenu pop_up(menu.get(), nullptr, {.focused = true});
    if (pop_up.show(0, nullptr) == -1) {
        return;
    }
    if (chosen_special_track_type != type) {
        chosen_special_track_type = type;
        obtain_views()->refresh_views();
        refresh_menu_pending = true;
        redraw_pending = 1;
    }
    set_tool_mode(EditorToolMode::add_special_track);
    refresh_panels();
}

namespace {
enum class MirrorChoice {
    none = -1,
    north_south = 0,
    west_east = 1,
};

constexpr std::size_t MOVE_WINDOW_INDEX = 6;

constexpr std::size_t MIRROR_WINDOW_INDEX = 7;

constexpr std::size_t ROTATE_WINDOW_INDEX = 8;
}

bool Editor::is_apply_press(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (input_blocked()) {
        return false;
    }
    if (data->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::pressed)) {
        return false;
    }
    return source->has_identifier("apply.button");
}

engine::gui::Window* Editor::obtain_move_window() {
    if (panel_windows[MOVE_WINDOW_INDEX] != nullptr) {
        return panel_windows[MOVE_WINDOW_INDEX].get();
    }
    auto* const callback = create_event_callback(&Editor::handle_move_event);
    engine::IntrusivePointer<engine::RefObject> callback_reference(callback);
    {
        engine::FilePath const path("base:data/gui/editor/coaster/move.xml");
        auto loaded = engine::gui::load_window_file(path, callback, nullptr);
        panel_windows[MOVE_WINDOW_INDEX] = std::move(loaded);
    }
    panel_windows[MOVE_WINDOW_INDEX]->set_view_text("movexunit.label", current_length_unit_name());
    panel_windows[MOVE_WINDOW_INDEX]->set_view_text("moveyunit.label", current_length_unit_name());
    panel_windows[MOVE_WINDOW_INDEX]->set_view_text("movezunit.label", current_length_unit_name());
    panel_windows[MOVE_WINDOW_INDEX]->set_view_numeric("movex.textfield", 0.0);
    panel_windows[MOVE_WINDOW_INDEX]->set_view_numeric("movey.textfield", 0.0);
    panel_windows[MOVE_WINDOW_INDEX]->set_view_numeric("movez.textfield", 0.0);
    return panel_windows[MOVE_WINDOW_INDEX].get();
}

bool Editor::handle_move_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    auto* const editor = this;
    if (!is_apply_press(source, data)) {
        return false;
    }
    if (editor->coaster == nullptr || editor->coaster->frozen) {
        return true;
    }
    auto* const window = editor->obtain_move_window();
    engine::Vector3<double> translation{};
    engine::Vector3<double> origin{};
    window->get_view_numeric("movex.textfield", &translation.x);
    window->get_view_numeric("movey.textfield", &translation.y);
    window->get_view_numeric("movez.textfield", &translation.z);
    translation.x = unit_system().get()->length_from_unit(translation.x);
    translation.y = unit_system().get()->length_from_unit(translation.y);
    translation.z = unit_system().get()->length_from_unit(translation.z);
    if (translation.x == 0.0 && translation.y == 0.0 && translation.z == 0.0) {
        return true;
    }
    auto* const park = editor->park.get();
    auto command = TransformCoasterCommand::create(park, park->coaster_index(editor->coaster.get()), &translation, &origin, CoasterTransformType::none);
    editor->commit_reference(command.get());
    return true;
}

engine::gui::Window* Editor::obtain_mirror_window() {
    if (panel_windows[MIRROR_WINDOW_INDEX] != nullptr) {
        return panel_windows[MIRROR_WINDOW_INDEX].get();
    }
    auto* const callback = create_event_callback(&Editor::handle_mirror_event);
    engine::IntrusivePointer<engine::RefObject> callback_reference(callback);
    {
        engine::FilePath const path("base:data/gui/editor/coaster/mirror.xml");
        auto loaded = engine::gui::load_window_file(path, callback, nullptr);
        panel_windows[MIRROR_WINDOW_INDEX] = std::move(loaded);
    }
    panel_windows[MIRROR_WINDOW_INDEX]->set_view_integer("mirror.radiogroup", 0);
    return panel_windows[MIRROR_WINDOW_INDEX].get();
}

bool Editor::handle_mirror_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    auto* const editor = this;
    if (!is_apply_press(source, data)) {
        return false;
    }
    if (editor->coaster == nullptr || editor->coaster->frozen) {
        return true;
    }
    auto* const window = editor->obtain_mirror_window();
    engine::Vector3<double> const unchanged{};
    auto selection = static_cast<std::int32_t>(MirrorChoice::none);
    window->get_view_integer("mirror.radiogroup", &selection);
    auto const mirror = static_cast<MirrorChoice>(selection) == MirrorChoice::west_east ? CoasterTransformType::mirror_across_yz
                                                                                         : CoasterTransformType::mirror_across_xy;
    auto* const park = editor->park.get();
    auto command = TransformCoasterCommand::create(park, park->coaster_index(editor->coaster.get()), &unchanged, &unchanged, mirror);
    editor->commit_reference(command.get());
    return true;
}

engine::gui::Window* Editor::obtain_rotate_window() {
    if (panel_windows[ROTATE_WINDOW_INDEX] != nullptr) {
        return panel_windows[ROTATE_WINDOW_INDEX].get();
    }
    auto* const callback = create_event_callback(&Editor::handle_rotate_event);
    engine::IntrusivePointer<engine::RefObject> callback_reference(callback);
    {
        engine::FilePath const path("base:data/gui/editor/coaster/rotate.xml");
        auto loaded = engine::gui::load_window_file(path, callback, nullptr);
        panel_windows[ROTATE_WINDOW_INDEX] = std::move(loaded);
    }
    panel_windows[ROTATE_WINDOW_INDEX]->set_view_text("pivotxunit.label", current_length_unit_name());
    panel_windows[ROTATE_WINDOW_INDEX]->set_view_text("pivotzunit.label", current_length_unit_name());
    panel_windows[ROTATE_WINDOW_INDEX]->set_view_numeric("pivotx.textfield", 0.0);
    panel_windows[ROTATE_WINDOW_INDEX]->set_view_numeric("pivotz.textfield", 0.0);
    panel_windows[ROTATE_WINDOW_INDEX]->set_view_numeric("roty.textfield", 0.0);
    return panel_windows[ROTATE_WINDOW_INDEX].get();
}

bool Editor::handle_rotate_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    auto* const editor = this;
    if (!is_apply_press(source, data)) {
        return false;
    }
    if (editor->coaster == nullptr) {
        return true;
    }
    auto* const window = editor->obtain_rotate_window();
    engine::Vector3<double> const translation{};
    engine::Vector3<double> pivot{};
    window->get_view_numeric("pivotx.textfield", &pivot.x);
    window->get_view_numeric("pivotz.textfield", &pivot.z);
    pivot.x = unit_system().get()->length_from_unit(pivot.x);
    pivot.z = unit_system().get()->length_from_unit(pivot.z);
    window->get_view_numeric("roty.textfield", &pivot.y);
    pivot.y = engine::radians(pivot.y);
    if (!(std::fabs(pivot.y) >= 0x1p-22)) {
        return true;
    }
    auto* const park = editor->park.get();
    auto command = TransformCoasterCommand::create(park, park->coaster_index(editor->coaster.get()), &translation, &pivot, CoasterTransformType::none);
    editor->commit_reference(command.get());
    return true;
}

void Editor::show_rotate_window() {
    if (park == nullptr || coaster == nullptr) {
        return;
    }
    auto* const window = obtain_rotate_window();
    if (window->is_open()) {
        return;
    }
    QuerySingleSelectedPickObjectIterator iterator;
    if (park != nullptr) {
        park->apply_visitor(PickVisitMode::every_pick, &iterator);
        auto* const object = static_cast<PickObject*>(iterator.object);
        if (object != nullptr) {
            auto const index = iterator.index;
            if (object->pick_count() != 0) {
                auto const position = object->pick_position(index);
                window->set_view_numeric("pivotx.textfield", static_cast<double>(position.x));
                window->set_view_numeric("pivotz.textfield", static_cast<double>(position.z));
            }
        }
    }
    window->show();
    window->set_view_focus("roty.textfield", true);
}

namespace {
constexpr std::int32_t MAXIMUM_COASTER_NAME_LENGTH = 0x1e;

constexpr engine::Vector3<float> INITIAL_ORIGIN_DIRECTION = {.x = 0.0f, .y = 0.0f, .z = -1.0f};

constexpr engine::Vector3<float> INITIAL_ORIGIN_UP = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
}

void Editor::commit_reference(engine::RefObject* reference) {
    if (reference == nullptr || park == nullptr) {
        return;
    }
    engine::JobState job_state;
    park->execute(&job_state, static_cast<NLCommand*>(reference));
}

void Editor::reset_initial_position() {
    auto* const park = this->park.get();
    if (park == nullptr) {
        return;
    }
    engine::Vector3<float> const position{};
    auto command = ParkSetInitialPosCommand::create(park, false, position, 0.0f, 0.0f);
    commit_reference(command.get());
    command.reset();
    if (this->park != nullptr) {
        update_park_start_view(this->park.get());
    }
}

void Editor::set_initial_position() {
    if (park == nullptr || hover_view == nullptr) {
        return;
    }
    auto* const active_view = hover_view->active_view;
    if (active_view == nullptr || active_view->orthogonal) {
        return;
    }
    auto* const perspective_view = dynamic_cast<PerspectiveCommonView*>(active_view);
    if (perspective_view == nullptr || perspective_view->controller == nullptr) {
        return;
    }
    engine::Vector3<float> position;
    float pitch;
    float yaw;
    if (!perspective_view->controller->position_and_angles(position, pitch, yaw)) {
        return;
    }
    if (park->initial_view == InitialView::walk) {
        for (std::int32_t attempt = 0; attempt != 0x14; ++attempt) {
            ViewOrigin origin{};
            origin.direction = INITIAL_ORIGIN_DIRECTION;
            origin.up = INITIAL_ORIGIN_UP;
            origin.tight_ground_margin = false;
            origin.loose_ground_margin = true;
            origin.blend_transition = true;
            view_origin_from_angles(position, origin, pitch, yaw);
            origin.tight_ground_margin = true;
            origin.loose_ground_margin = true;
            auto const lifted = origin.position.y + 0.1f;
            origin.position.y = lifted;
            clamp_view_origin(origin);
            if (origin.position.y < lifted + -0.001f) {
                break;
            }
            position = origin.position;
        }
    }
    auto command = ParkSetInitialPosCommand::create(park.get(), true, position, pitch, yaw);
    commit_reference(command.get());
    command.reset();
    if (park != nullptr) {
        update_park_start_view(park.get());
    }
}

void Editor::recompute_background() {
    auto* const park = this->park.get();
    if (park == nullptr || park->environment->generated_background == 0) {
        return;
    }
    WaitCursorScope const wait_cursor(engine::gui::is_initialized());
    engine::JobState job;
    engine::set_job_status(job, "Recompute Background", engine::JobStatusStyle::plain);
    this->park->recreate_background(job);
    obtain_views()->refresh_views();
    redraw_pending = 1;
    refresh_panels();
}

void Editor::prepare_path_list() {
    if (park == nullptr) {
        return;
    }
    for (auto const& reference : pending_commands) {
        if (reference != nullptr) {
            return;
        }
    }
    accumulated_paste_offset = 0;
    if (path_list == nullptr) {
        path_list = std::make_unique<EditorPathList>();
    }
    auto const* const view = static_cast<EditView const*>(active_edit_view.get());
    auto* const primary_object = selected_pick_object.get();
    auto const local = view != nullptr && view->view_mode.local != 0;
    auto const frame = local && primary_object != nullptr ? static_cast<PickObject*>(primary_object)->pick_frame(selected_pick_index)
                                                          : engine::Matrix4x3rm<double>::identity();
    path_list->rebuild(park.get(), coaster.get(), frame, primary_object);
    if (tool_mode == EditorToolMode::click_paste && path_list->support_template == nullptr) {
        set_tool_mode(EditorToolMode::select_modify);
    }
    obtain_views()->refresh_views();
    refresh_menu_pending = true;
    redraw_pending = 1;
    refresh_panels();
}

void Editor::toggle_coaster_frozen() {
    if (park == nullptr || coaster == nullptr) {
        return;
    }
    if (coaster->frozen) {
        auto command = FreezeUnfreezeCoasterCommand::create(park.get(), park->coaster_index(coaster.get()), false);
        commit_reference(command.get());
        return;
    }
    park->reset_edit_session();
    selected_pick_object.reset();
    selected_pick_index = -1;
    auto* const park = this->park.get();
    auto command = FreezeUnfreezeCoasterCommand::create(park, park->coaster_index(coaster.get()), true);
    commit_reference(command.get());
    command.reset();
    set_tool_mode(EditorToolMode::select_modify);
    refresh_panels();
}

void Editor::delete_coaster() {
    if (park == nullptr || coaster == nullptr) {
        return;
    }
    std::string text = "Are you sure to delete the '";
    text.append(coaster->name());
    text.append("' coaster?");
    auto const buttons = engine::gui::MessageDialogFlag::yes_no | engine::gui::MessageDialogFlag::question_icon;
    if (engine::gui::MessageDialog::show_modal(application_name, text.c_str(), &buttons) != engine::gui::DialogResult::answered_yes) {
        return;
    }
    auto* const park = this->park.get();
    auto command = create_delete_coaster_command(park, park->coaster_index(coaster.get()));
    commit_reference(command.get());
}

void Editor::coaster_new() {
    if (park == nullptr) {
        return;
    }
    auto buttons = engine::gui::StringEditFlag::trims_text | engine::gui::StringEditFlag::requires_input;
    std::string name;
    if (!engine::gui::StringEditDialog::show_modal(&buttons, "New Coaster", "Name:", name, MAXIMUM_COASTER_NAME_LENGTH)) {
        return;
    }
    engine::IntrusivePointer<NLCommand> const command{new NewCoasterCommand(park.get(), name.c_str())};
    commit_reference(command.get());
}

void Editor::add_command(engine::gui::PressHandlers* handlers, char const* identifier, EditorCommand command) {
    engine::gui::Dialog::add_press_handler(*handlers, identifier, [this, command] {
        EditorCommandClosure closure{.editor = this};
        invoke_editor_command(command, &closure);
    });
}

void Editor::add_tool_commands(engine::gui::PressHandlers* handlers) {
    for (auto const tool : editor_tool_modes) {
        auto const names = tool_names(tool);
        if (names.name == nullptr || names.name[0] == '\0') {
            continue;
        }
        engine::gui::Dialog::add_press_handler(*handlers, names.name, [this, tool] {
            set_tool_mode(tool);
            refresh_panels();
        });
    }
}

void Editor::add_developer_commands(engine::gui::PressHandlers* handlers) {
    add_command(handlers, "edit.experimental.soundlooper", EditorCommand::experimental_soundlooper);
    add_command(handlers, "edit.develop.treeittool.button", EditorCommand::develop_treeittool);
    add_command(handlers, "edit.develop.unfreezeall.button", EditorCommand::develop_unfreezeall);
    add_command(handlers, "edit.develop.freezeall.button", EditorCommand::develop_freezeall);
}

void Editor::create_dispatcher() {
    press_handlers = std::make_unique<engine::gui::PressHandlers>();
    auto* const handlers = press_handlers.get();
    add_command(handlers, "edit.file.new", EditorCommand::file_new);
    add_command(handlers, "edit.file.open", EditorCommand::file_open);
    add_command(handlers, "edit.file.reloadpark", EditorCommand::file_reloadpark);
    add_command(handlers, "edit.file.save", EditorCommand::file_save);
    add_command(handlers, "edit.file.close", EditorCommand::file_close);
    add_command(handlers, "edit.file.savepackage", EditorCommand::file_savepackage);
    add_command(handlers, "edit.file.extractpackage", EditorCommand::file_extractpackage);
    add_command(handlers, "edit.file.end", EditorCommand::file_end);
    add_command(handlers, "edit.file.preferences", EditorCommand::file_preferences);
    add_command(handlers, "edit.file.setup", EditorCommand::file_setup);
    add_command(handlers, "edit.file.clearrecent", EditorCommand::file_clearrecent);
    add_command(handlers, "edit.help.help", EditorCommand::help_help);
    add_command(handlers, "gui.undo", EditorCommand::gui_undo);
    add_command(handlers, "gui.redo", EditorCommand::gui_redo);
    add_command(handlers, "gui.copy", EditorCommand::gui_copy);
    add_command(handlers, "gui.paste", EditorCommand::gui_paste);
    add_command(handlers, "gui.delete", EditorCommand::gui_delete);
    add_command(handlers, "edit.park.settings", EditorCommand::park_settings);
    add_command(handlers, "edit.park.overlays", EditorCommand::park_overlays);
    add_command(handlers, "edit.park.environment", EditorCommand::park_environment);
    add_command(handlers, "edit.park.setinitialpos.button", EditorCommand::park_setinitialpos);
    add_command(handlers, "edit.park.resetinitialpos.button", EditorCommand::park_resetinitialpos);
    add_command(handlers, "edit.park.movetoinitialpos.button", EditorCommand::park_movetoinitialpos);
    add_command(handlers, "edit.park.environmenteditor", EditorCommand::park_environmenteditor);
    add_command(handlers, "edit.coaster.new", EditorCommand::coaster_new);
    add_command(handlers, "edit.coaster.importcoaster", EditorCommand::coaster_importcoaster);
    add_command(handlers, "edit.coaster.delete", EditorCommand::coaster_delete);
    add_command(handlers, "edit.coaster.move", EditorCommand::coaster_move);
    add_command(handlers, "edit.coaster.mirror", EditorCommand::coaster_mirror);
    add_command(handlers, "edit.coaster.rotate", EditorCommand::coaster_rotate);
    add_command(handlers, "edit.coaster.properties", EditorCommand::coaster_properties);
    add_command(handlers, "edit.coaster.togglefreeze", EditorCommand::coaster_togglefreeze);
    add_command(handlers, "edit.track.segmentsettings", EditorCommand::track_segmentsettings);
    add_command(handlers, "edit.track.sectiontype", EditorCommand::track_sectiontype);
    add_command(handlers, "edit.track.sectionsettings", EditorCommand::track_sectionsettings);
    add_command(handlers, "edit.track.connect", EditorCommand::track_connect);
    add_command(handlers, "edit.track.splitup", EditorCommand::track_splitup);
    add_command(handlers, "edit.track.makestraight", EditorCommand::track_makestraight);
    add_command(handlers, "edit.track.makestraight2d", EditorCommand::track_makestraight2d);
    add_command(handlers, "choosespecialtrack.button", EditorCommand::choosespecialtrack);
    add_command(handlers, "specialtrackproperties.button", EditorCommand::specialtrackproperties);
    add_command(handlers, "edit.element.addelement", EditorCommand::element_addelement);
    add_command(handlers, "edit.element.newformulaelement.button", EditorCommand::element_newformulaelement);
    add_command(handlers, "edit.element.forcevectordesigner.button", EditorCommand::element_forcevectordesigner);
    add_command(handlers, "edit.element.savetrack", EditorCommand::element_savetrack);
    add_command(handlers, "edit.element.depump", EditorCommand::element_depump);
    add_tool_commands(handlers);
    add_command(handlers, "edit.view.vertexpanel", EditorCommand::view_vertexpanel);
    add_command(handlers, "edit.view.rollpointpanel", EditorCommand::view_rollpointpanel);
    add_command(handlers, "edit.view.4dparameterpanel", EditorCommand::view_4dparameterpanel);
    add_command(handlers, "edit.view.tracktriggerpanel", EditorCommand::view_tracktriggerpanel);
    add_command(handlers, "edit.view.consolewindow", EditorCommand::view_consolewindow);
    add_command(handlers, "edit.supports.cleargenerated", EditorCommand::supports_cleargenerated);
    add_command(handlers, "edit.supports.atomizeprefab", EditorCommand::supports_atomizeprefab);
    add_command(handlers, "edit.supports.define", EditorCommand::supports_define);
    add_command(handlers, "edit.supports.beamnodetofreenode", EditorCommand::supports_beamnodetofreenode);
    add_command(handlers, "edit.supports.chooseprefab", EditorCommand::supports_chooseprefab);
    add_command(handlers, "edit.supports.supportspanel", EditorCommand::supports_supportspanel);
    add_command(handlers, "edit.supports.freenodepanel", EditorCommand::supports_freenodepanel);
    add_command(handlers, "edit.supports.prefabpanel", EditorCommand::supports_prefabpanel);
    add_command(handlers, "edit.supports.woodengenerator", EditorCommand::supports_woodengenerator);
    add_command(handlers, "edit.terrain.clearmarkers", EditorCommand::terrain_clearmarkers);
    add_command(handlers, "edit.terrain.selectrectmarkers", EditorCommand::terrain_selectrectmarkers);
    add_command(handlers, "edit.terrain.settings", EditorCommand::terrain_settings);
    add_command(handlers, "edit.terrain.smooth", EditorCommand::terrain_smooth);
    add_command(handlers, "edit.terrain.setheight", EditorCommand::terrain_setheight);
    add_command(handlers, "edit.terrain.flatten.button", EditorCommand::terrain_flatten);
    add_command(handlers, "edit.terrain.generate", EditorCommand::terrain_generate);
    add_command(handlers, "edit.terrain.recomputebackground", EditorCommand::terrain_recomputebackground);
    add_command(handlers, "edit.terrain.autopaint", EditorCommand::terrain_autopaint);
    add_command(handlers, "edit.scenery.choose", EditorCommand::scenery_choose);
    add_command(handlers, "edit.scenery.choosefromselected", EditorCommand::scenery_choosefromselected);
    add_command(handlers, "edit.scenery.properties", EditorCommand::scenery_properties);
    add_command(handlers, "edit.scenery.nl2scoeditor", EditorCommand::scenery_nl2scoeditor);
    add_command(handlers, "edit.scenery.nl2mateditor", EditorCommand::scenery_nl2mateditor);
    add_command(handlers, "showoverview.button", EditorCommand::showoverview);
    add_command(handlers, "edit.scenery.reload", EditorCommand::scenery_reload);
    add_command(handlers, "edit.scenery.lightpatterncreator", EditorCommand::scenery_lightpatterncreator);
    add_command(handlers, "edit.scripting.nl2scripteditor", EditorCommand::scripting_nl2scripteditor);
    add_command(handlers, "edit.scripting.executeplugin", EditorCommand::scripting_executeplugin);
    add_command(handlers, "edit.scripting.videocolorsdecode", EditorCommand::scripting_videocolorsdecode);
    add_command(handlers, "edit.scripting.generateapistubs", EditorCommand::scripting_generateapistubs);
    add_command(handlers, "edit.importexport.importtrack", EditorCommand::importexport_importtrack);
    add_command(handlers, "edit.importexport.exporttrack", EditorCommand::importexport_exporttrack);
    add_command(handlers, "edit.importexport.exporttrackspeeds", EditorCommand::importexport_exporttrackspeeds);
    add_command(handlers, "edit.importexport.exporttracksections", EditorCommand::importexport_exporttracksections);
    add_command(handlers, "edit.importexport.importsupports", EditorCommand::importexport_importsupports);
    add_command(handlers, "edit.importexport.exportsupports", EditorCommand::importexport_exportsupports);
    add_command(handlers, "edit.importexport.importterrain", EditorCommand::importexport_importterrain);
    add_command(handlers, "edit.importexport.exportterrain", EditorCommand::importexport_exportterrain);
    add_command(handlers, "edit.importexport.terrainfromscenery", EditorCommand::importexport_terrainfromscenery);
    add_command(handlers, "edit.importexport.exportterrainlayer", EditorCommand::importexport_exportterrainlayer);
    add_command(handlers, "edit.importexport.importscenery", EditorCommand::importexport_importscenery);
    add_command(handlers, "edit.importexport.exportscenery", EditorCommand::importexport_exportscenery);
    if (developer_mode()) {
        add_developer_commands(handlers);
    }
    add_command(handlers, "edit.experimental.alphanizer", EditorCommand::experimental_alphanizer);
}

namespace {
constexpr std::int32_t NO_INDEX = -1;

constexpr double THIRDS_DIVISOR = 3.0;

constexpr double VERTEX_WEIGHT = 1.0;
}

void Editor::connect_special_tracks(engine::JobState* job, NLSpecialTrack* start_special_track, std::int32_t start_index, NLSpecialTrack* end_special_track,
                                      std::int32_t end_index) {
    ASSERT(start_index != NO_INDEX);
    ASSERT(start_index >= 0 && start_index < static_cast<std::int32_t>(start_special_track->previous_connections.size()));
    ASSERT(end_index != NO_INDEX);
    ASSERT(end_index >= 0 && end_index < static_cast<std::int32_t>(end_special_track->next_connections.size()));
    auto const plug_position = end_special_track->next_connection_position(end_index);
    auto const socket_position = start_special_track->previous_connection_position(start_index);
    auto const delta = socket_position - plug_position;
    auto const distance = engine::length(delta);
    engine::Vector3<double> direction;
    double reach = 0;
    if (!(distance < engine::negligible_magnitude<double>)) {
        direction = delta * (1.0 / distance);
        reach = distance;
    }
    auto const first_position = plug_position + direction * (reach / THIRDS_DIVISOR);
    auto const second_position = plug_position + direction * ((reach + reach) / THIRDS_DIVISOR);
    auto const track_count = static_cast<std::int32_t>(coaster->custom_tracks.size());
    begin_command_group(job);
    {
        auto const coaster_index = park->coaster_index(coaster.get());
        auto command = AddVertexCommand::create(park.get(), coaster_index, track_count, 0, &first_position, false, false, false, VERTEX_WEIGHT);
        execute_command(job, command.get());
    }
    {
        auto const coaster_index = park->coaster_index(coaster.get());
        auto command = AddVertexCommand::create(park.get(), coaster_index, track_count, 1, &second_position, false, false, false, VERTEX_WEIGHT);
        execute_command(job, command.get());
    }
    auto const coaster_index = park->coaster_index(coaster.get());
    auto const start_special_track_index = coaster->special_track_index(start_special_track);
    auto socket_command =
        ConnectCommand::create(park.get(), coaster_index, NO_INDEX, track_count, start_special_track_index, start_index, NO_INDEX, NO_INDEX);
    execute_command(job, socket_command.get());
    {
        auto const plug_coaster_index = park->coaster_index(coaster.get());
        auto const end_special_track_index = coaster->special_track_index(end_special_track);
        auto plug_command =
            ConnectCommand::create(park.get(), plug_coaster_index, track_count, NO_INDEX, NO_INDEX, NO_INDEX, end_special_track_index, end_index);
        execute_command(job, plug_command.get());
    }
    end_command_group(job, socket_command->name());
}

void Editor::on_connect() {
    engine::JobState job;
    if (coaster == nullptr) {
        return;
    }
    std::int32_t start_track_index = NO_INDEX;
    NLSpecialTrack* start_special_track = nullptr;
    std::int32_t start_index = NO_INDEX;
    std::int32_t end_track_index = NO_INDEX;
    NLSpecialTrack* end_special_track = nullptr;
    std::int32_t end_index = NO_INDEX;
    if (!coaster->selected_connection_vertices(&start_track_index, &start_special_track, &start_index, &end_track_index, &end_special_track, &end_index)) {
        return;
    }
    if (start_special_track != nullptr && end_special_track != nullptr) {
        connect_special_tracks(&job, start_special_track, start_index, end_special_track, end_index);
        return;
    }
    auto* const park = this->park.get();
    auto const coaster_index = park->coaster_index(coaster.get());
    auto const start_special_track_index = coaster->special_track_index(start_special_track);
    auto const end_special_track_index = coaster->special_track_index(end_special_track);
    auto command = ConnectCommand::create(park, coaster_index, start_track_index, end_track_index, start_special_track_index, start_index,
                                            end_special_track_index, end_index);
    execute_command(&job, command.get());
}

EditorMessage& Editor::message(std::size_t index) {
    return messages[index];
}

EditorMessage& Editor::message(EditorMessageIndex index) {
    return messages[static_cast<std::size_t>(index)];
}

namespace {
void store_editor_view_configuration(Settings* settings, std::size_t index, EditView const* view) {
    auto& configuration = settings->edit_views[index];
    configuration.field_of_view_y = view->field_of_view;
    configuration.mode = view->view_mode.mode;
    configuration.spline_view_mode = view->view_mode.spline_view_mode;
    configuration.grid = (view->view_mode.grid & 1u) != 0;
    configuration.snap = (view->view_mode.snap & 1u) != 0;
    configuration.local = (view->view_mode.local & 1u) != 0;
}

void store_editor_view_draw_options(Settings* settings, std::size_t index, EditView const* view) {
    settings->edit_views[index].draw = view->draw_options;
}
}

void Editor::assign_messages() {
    message(0).text.assign("Not implemented yet");
    message(1).text.assign("A park needs to be opened");
    message(2).text.assign("The current park filepath is invalid");
    message(EditorMessageIndex::current_park_read_only).text.assign("The current park is read only");
    message(3).text.assign("The park was not modified since the last save");
    message(4).text.assign("The park file is an internal or read-only file and cannot be modified and saved");
    message(5).text.assign("Package files cannot be edited");
    message(6).text.assign("A package needs to be opened");
    message(9).text.assign("No Scene Objects selected");
    message(10).text.assign("A single scene object needs to be selected");
    message(15).text.assign("Scale cannot be edited for this type of object");
    message(16).text.assign("Uniform Scale is activated");
    message(EditorMessageIndex::uniform_scale_forced).text.assign("Uniform Scale is always activated for this type of object");
    message(17).text.assign("Rotation cannot be edited for this type of object");
    message(11).text.assign("A single vertex needs to be selected");
    message(12).text.assign("This vertex cannot be restricted");
    message(13).text.assign("A series of vertices must be selected");
    message(14).text.assign("Some vertices need to be selected");
    message(18).text.assign("Vertex must not be locked");
    message(19).text.assign("A single Roll Point needs to be selected");
    message(20).text.assign("A single 4D Parameter Point needs to be selected");
    message(21).text.assign("A singe Track Trigger Point needs to be selected");
    message(22).text.assign("No scene object chosen");
    message(23).text.assign("Package files cannot be saved");
    message(24).text.assign("No entry in the recent file list");
    message(25).text.assign("A coaster needs to be available");
    message(26).text.assign("A coaster needs to be selected");
    message(39).text.assign("The coaster needs to be unfrozen");
    message(41).text.assign("The coaster needs to be frozen");
    message(27).text.assign("The first and the last vertex of two separate tracks need to be selected");
    message(28).text.assign("A vertex needs to be selected");
    message(29).text.assign("A series of vertices needs to be selected");
    message(30).text.assign("A Special Track type must be chosen");
    message(31).text.assign("A Special Track must be selected");
    message(32).text.assign("No object selected");
    message(33).text.assign("The current view must be orthogonal");
    message(34).text.assign("The current view must be perspective");
    message(35).text.assign("A Segment needs to be selected");
    message(36).text.assign("One Segment Section needs to be selected");
    message(37).text.assign("The type cannot be changed for this section");
    message(38).text.assign("This section has no settings");
    message(42).text.assign("The park does not have terrain");
    message(43).text.assign("Environment does not have a generated background");
    message(40).text.assign("The last vertex of a standard track needs to be selected");
    message(44).text.assign("A Support Prefab needs to be chosen");
    message(45).text.assign("Scenery objects or a support structure needs to be copied to the clipboard");
    message(46).text = message(45).text;
    message(47).text.assign("A Support Prefab needs to be selected");
    message(49).text.assign("Supports need to be selected");
    message(50).text.assign("There are no invalid references");
    message(48).text.assign("A beam node needs to be selected");
}

void Editor::initialize_scalars() {
    vertex_tool_vertex_index = -1;
    vertex_tool_track_index = -1;
    vertex_tool_special_track_hovered = false;
    vertex_preview_shown = false;
    chosen_special_track_type = SpecialTrackType::none;
    pick_move_type = PickMoveType::none;
    hovered_pick_index = -1;
    hovered_pick_object = nullptr;
    first_buffer_corner = {};
    second_buffer_corner = {};
    command_group_depth = 0;
    side_window_kind = EditorSideWindowKind::none;
    tool_mode = EditorToolMode::select_modify;
    active_side_window = nullptr;
    terrain_marker_pressed = false;
    terrain_auto_smooth = true;
    terrain_influence_size = 1;
    terrain_intensity = 15;
    scenery_add_on_plane = false;
    skips_reflection_cube_map = false;
    refresh_view_pending = false;
    refresh_second_pending = false;
    refresh_first_pending = false;
    refresh_third_pending = false;
    refresh_menu_pending = false;
    redraw_pending = 0;
    chosen_support_prefab = nullptr;
    mouse_look_flag = false;
    path_selection_cleared_by_right_button = false;
    accumulated_paste_offset = 0;
}

void Editor::initialize_block() {
    auto& block = support_settings;
    block.footer_connection_style = FooterConnectionStyle::simple;
    block.footer_base_style = FooterType::steel_box;
    block.beam_node_type = BeamNodeType::standard_node;
    block.beam_lod_priority = 0;
    block.keeps_beam_size = false;
    block.custom_rail_connector_size = 0;
    block.rail_connector_size_editable = false;
    block.dims_tunnel = false;
    block.no_start_cap = false;
    block.no_end_cap = false;
    block.no_caps_for_lods = false;
    block.display_screws = false;
    block.absolute_roll = false;
    block.color_mode = 1;
    block.beam_type = BeamType::pipe;
    block.color = -1;
    block.footer_height_offset = 0.3f;
    block.rail_connector_style = 2;
    block.beam_rotation_degrees = 0.0f;
    block.beam_size = {0.4064f, 0.4064f};
    block.footer_rotation_degrees = 0.0f;
    block.rail_connector_size = 0;
    block.beam_offset = 0;
    block.start_height_offset = 0;
    block.start_extension = 0;
    block.end_extension = 0;
    block.end_height_offset = 0;
}

void Editor::create_repaint_callback() {
    engine::RefObject* const callback = new engine::gui::MethodFunctionGuiGeneralCallback<Editor>(this, &Editor::update_refresh_time);
    repaint_callback.reset(callback);
    engine::gui::register_repaint_listener(repaint_callback.get());
}

EditorToolNames Editor::tool_names(EditorToolMode tool) const {
    return tool_table->tools.names(tool);
}

void Editor::update_refresh_time() {
    last_refresh_milliseconds = static_cast<std::uint32_t>(engine::System::milliseconds());
}

Editor::Editor(engine::JobState* job) {
    tool_table = std::make_unique<EditorToolTable>();
    create_dispatcher();
    populate_profile_lists();
    bitmap_cache.reset(new BitmapCache());
    initialize_scalars();
    assign_messages();
    selection_shader = create_editor_first_shader(job);
    view_overlay_shader = create_editor_second_shader(job);
    overlay_shader = create_editor_overlay_shader(job);
    initialize_block();
    selected_pick_index = -1;
    create_repaint_callback();
    filling_support_panels = false;
    filling_support_settings_panel = false;
    filling_free_node_panel = false;
    filling_prefab_panel = false;
}

Editor::~Editor() {
    for (std::size_t index = 0; index != 4; ++index) {
        auto* const view = obtain_views()->views[index].get();
        store_editor_view_configuration(mutable_settings(), index, view);
    }
    if (repaint_callback != nullptr) {
        engine::gui::unregister_repaint_listener(repaint_callback.get());
        repaint_callback.reset();
    }
    remember_panel_rects();
    for (std::size_t index = 0; index != 3; ++index) {
        panel_windows[index].reset();
    }
    edit_windows[0].reset();
    if (edit_windows[1] != nullptr) {
        auto const* const dialog = static_cast<ForceVectorDesignerDialog const*>(edit_windows[1].get());
        mutable_settings()->fvd = dialog->design.settings;
    }
    edit_windows[1].reset();
    scenery_object_editor_window.reset();
    material_editor_owner.reset();
    for (std::size_t index = 3; index != 9; ++index) {
        panel_windows[index].reset();
    }
    park_side_window.reset();
    coaster_window.reset();
    track_window.reset();
    element_window.reset();
    supports_window.reset();
    terrain_window.reset();
    scenery_window.reset();
    reserved_side_windows[0].reset();
    reserved_side_windows[1].reset();
    paths_window.reset();
    import_export_window.reset();
    scripting_window.reset();
    toolbar_window.reset();
    status_window.reset();
    for (std::size_t index = 9; index != 12; ++index) {
        panel_windows[index].reset();
    }
    if (views != nullptr) {
        for (std::size_t index = 0; index != 4; ++index) {
            store_editor_view_draw_options(mutable_settings(), index, views->views[index].get());
        }
        views.reset();
    }
    terrain_dialogs[0].reset();
    terrain_dialogs[1].reset();
    alt_pac_tool.reset();
    environment_editor_window.reset();
    tree_tool.reset();
    coaster.reset();
    for (std::size_t index = 0; index != 6; ++index) {
        edit_objects[index].reset();
    }
    hover_edit_object.reset();
    edit_objects[6].reset();
    path_list.reset();
    chosen_support_prefab = nullptr;
    support_prefab_path.clear();
    mouse_look_view.reset();
    mouse_look_camera = nullptr;
    mouse_look_flag = false;
    selection_shader.reset();
    overlay_shader.reset();
    if (park != nullptr) {
        park.reset();
        ASSERT(false);
    }
    beam_start_handle.reset();
    tool_table.reset();
    grid_renderer.reset();
    press_handlers.reset();
}

namespace {
constexpr std::int32_t NO_COASTER_INDEX = -1;
}

void Editor::set_all_coasters_frozen(bool freeze) {
    if (park == nullptr) {
        return;
    }
    std::vector<std::int32_t> indices;
    auto const coaster_count = static_cast<std::uint32_t>(park->coasters.size());
    if (static_cast<std::int32_t>(coaster_count) < 1) {
        return;
    }
    for (std::uint64_t index = 0; index != coaster_count; ++index) {
        auto const& coasters = park->coasters;
        ASSERT_VECTOR_INDEX(index, coasters.size());
        if (coasters[index]->frozen == freeze) {
            continue;
        }
        indices.push_back(static_cast<std::int32_t>(index));
    }
    if (indices.empty()) {
        return;
    }
    engine::JobState job;
    InputBlockScope const input_block;
    WaitCursorScope const wait_cursor(engine::gui::is_initialized());
    auto const* const text = freeze ? "Freeze All Coasters" : "Unfreeze All Coasters";
    auto step = job.begin_progress_step(indices.size());
    engine::set_job_status(job, text, engine::JobStatusStyle::plain);
    if (freeze && park != nullptr) {
        park->reset_edit_session();
        selected_pick_object.reset();
        selected_pick_index = NO_COASTER_INDEX;
    }
    begin_command_group(&job);
    for (auto const coaster_index : indices) {
        auto command = FreezeUnfreezeCoasterCommand::create(park.get(), coaster_index, freeze);
        execute_command(&job, command.get());
        command.reset();
        step.set(1, nullptr);
    }
    end_command_group(&job, text);
    job.close_progress();
    if (freeze) {
        set_tool_mode(EditorToolMode::select_modify);
        refresh_panels();
    }
}

namespace {
constexpr auto SAVE_ELEMENT_TITLE = joined_text("Save ", application_name, " Element File");

constexpr double MINIMUM_HEADING_LENGTH = 0x1p-22;

constexpr std::size_t FORMULA_ELEMENT_DIALOG_INDEX = 0;

constexpr std::size_t FORCE_VECTOR_DESIGNER_DIALOG_INDEX = 1;

NLVertex* checked_vertex(CustomTrack const* track, std::uint64_t index) {
    ASSERT_VECTOR_INDEX(index, track->vertices.size());
    return track->vertices[index].get();
}

double element_heading(CustomTrack const* track, std::int32_t start, std::int32_t vertex_count) {
    auto const* const start_vertex = checked_vertex(track, static_cast<std::uint64_t>(static_cast<std::int64_t>(start)));
    auto directional = start_vertex->strict != 0;
    if (!directional && start == 0) {
        directional = track->closed_circuit == 0;
    }
    if (directional) {
        auto const next = start + 1 == vertex_count ? 0 : start + 1;
        if (next != start) {
            auto const* const from = track->vertex(start);
            auto const* const to = track->vertex(next);
            auto const delta_x = to->position.x - from->position.x;
            auto const delta_y = to->position.y - from->position.y;
            auto const delta_z = to->position.z - from->position.z;
            auto const length = std::sqrt(delta_x * delta_x + delta_y * delta_y + delta_z * delta_z);
            if (length >= MINIMUM_HEADING_LENGTH) {
                return std::atan2(delta_x, -delta_z);
            }
        }
    }
    auto const coord = track->step_coord_from_vertex_span_position(static_cast<double>(start));
    engine::Matrix4x3rm<double> frame;
    track->matrix_at(TrackTrace::heartline, coord, true, frame);
    return std::atan2(-frame.rows[0][2], frame.rows[2][2]);
}
}

engine::gui::Window* Editor::install_edit_dialog(std::size_t index, engine::gui::Window* created) {
    engine::IntrusivePointer<engine::gui::Window> loaded(created);
    edit_windows[index] = std::move(loaded);
    return edit_windows[index].get();
}

engine::gui::Window* Editor::obtain_formula_element_dialog() {
    if (edit_windows[FORMULA_ELEMENT_DIALOG_INDEX] != nullptr) {
        return edit_windows[FORMULA_ELEMENT_DIALOG_INDEX].get();
    }
    return install_edit_dialog(FORMULA_ELEMENT_DIALOG_INDEX, new FormulaElementDialog());
}

engine::gui::Window* Editor::obtain_force_vector_designer_dialog() {
    if (edit_windows[FORCE_VECTOR_DESIGNER_DIALOG_INDEX] != nullptr) {
        return edit_windows[FORCE_VECTOR_DESIGNER_DIALOG_INDEX].get();
    }
    auto* const dialog = new ForceVectorDesignerDialog();
    install_edit_dialog(FORCE_VECTOR_DESIGNER_DIALOG_INDEX, dialog);
    dialog->design.settings = mutable_settings()->fvd;
    return edit_windows[FORCE_VECTOR_DESIGNER_DIALOG_INDEX].get();
}

void Editor::save_track_element() {
    engine::JobState job;
    if (park == nullptr || coaster == nullptr) {
        return;
    }
    std::int32_t track_index;
    std::int32_t start;
    std::int32_t end;
    if (!coaster->selected_vertex_range(&track_index, &start, &end)) {
        return;
    }
    engine::IntrusivePointer<SaveNoLimits2ElementDialog> const dialog(new SaveNoLimits2ElementDialog());
    if (dialog->run_modal() != engine::gui::DialogResult::accepted) {
        return;
    }
    engine::FilePath chosen_path;
    auto const created_loader = engine::IntrusivePointer<engine::RefObject>{new ElementPreviewLoader(false)};
    engine::FilePath default_path;
    if (!choose_file(SAVE_ELEMENT_TITLE.data(), ".nl2elem", "nolimits::browsesaveelementfile", &default_path, "NoLimits 2 Element File (*.nl2elem)|*.nl2elem||", &chosen_path,
                     created_loader.get())) {
        return;
    }
    NoLimits2Element element;
    auto const custom_track_index = static_cast<std::uint64_t>(static_cast<std::int64_t>(track_index));
    ASSERT_VECTOR_INDEX(custom_track_index, coaster->custom_tracks.size());
    auto* const track = coaster->custom_tracks[custom_track_index].get();
    auto const vertex_count = static_cast<std::int32_t>(track->vertices.size());
    if (end < start) {
        ASSERT(track->closed_circuit != 0);
        if (start < vertex_count) {
            auto index = static_cast<std::int64_t>(start);
            do {
                element.add_vertex(checked_vertex(track, static_cast<std::uint64_t>(index)));
                ++index;
            } while (index != static_cast<std::int64_t>(vertex_count));
        }
        if (end >= 0) {
            std::int64_t index = 0;
            do {
                element.add_vertex(checked_vertex(track, static_cast<std::uint64_t>(index)));
            } while (index++ < end);
        }
        auto const roll_point_count = track->roll_point_count(false, false);
        if (roll_point_count >= 1) {
            auto const vertex_count_position = static_cast<double>(vertex_count);
            for (std::int32_t index = 0; index != roll_point_count; ++index) {
                auto const* const point = track->roll_point(index, false, false);
                auto const position = point->vertex_span_position;
                auto const in_tail = position >= static_cast<double>(start) && position < vertex_count_position;
                if (!in_tail && !(position >= 0.0 && position <= static_cast<double>(end))) {
                    continue;
                }
                element.add_roll_point_at(track, position, position, point->strict);
            }
        }
    } else {
        auto index = static_cast<std::int64_t>(start);
        do {
            element.add_vertex(checked_vertex(track, static_cast<std::uint64_t>(index)));
        } while (index++ < end);
        auto const start_coord = track->step_coord_from_vertex_span_position(static_cast<double>(start));
        auto const start_trace = track->trace_distance(TrackTrace::heartline, start_coord);
        auto const end_coord = track->step_coord_from_vertex_span_position(static_cast<double>(end));
        auto const end_trace = track->trace_distance(TrackTrace::heartline, end_coord);
        auto const roll_point_count = track->roll_point_count(true, true);
        if (roll_point_count >= 1) {
            auto const trace_length = end_trace - start_trace;
            for (std::int32_t roll_index = 0; roll_index != roll_point_count; ++roll_index) {
                auto const* const point = track->roll_point(roll_index, true, true);
                auto const at_start = start == 0 && point->is_track_start;
                auto const at_end = end == vertex_count - 1 && point->is_track_end;
                auto const position = point->vertex_span_position;
                double fraction;
                if (position >= static_cast<double>(start)) {
                    auto const within = position <= static_cast<double>(end);
                    if (!within && !at_start && !at_end) {
                        continue;
                    }
                    if (at_start || at_end) {
                        fraction = at_start ? 0.0 : 1.0;
                    } else {
                        auto const coord = track->step_coord_from_vertex_span_position(position);
                        auto const trace = track->trace_distance(TrackTrace::heartline, coord);
                        if (!(trace_length >= MINIMUM_HEADING_LENGTH)) {
                            continue;
                        }
                        if (!(trace >= start_trace)) {
                            continue;
                        }
                        fraction = (trace - start_trace) / trace_length;
                    }
                } else {
                    if (!at_start && !at_end) {
                        continue;
                    }
                    fraction = at_start ? 0.0 : 1.0;
                }
                if (!(fraction >= 0.0 && fraction <= 1.0)) {
                    continue;
                }
                element.add_roll_point_at(track, position, fraction, point->strict);
            }
        }
    }
    auto const heading = element_heading(track, start, vertex_count);
    auto const closed_circuit = track->closed_circuit;
    element.finish_track(heading, !closed_circuit && start == 0, !closed_circuit && end == vertex_count - 1);
    element.preview_image = dialog->preview;
    element.name = dialog->description;
    element.save(&job, &chosen_path);
}

void Editor::depump() {
    if (park == nullptr || coaster == nullptr) {
        return;
    }
    auto several = false;
    auto* const vertex = coaster->selected_vertex(&several);
    if (vertex == nullptr && !several) {
        return;
    }
    auto* const park = this->park.get();
    auto const coaster_index = park->coaster_index(coaster.get());
    auto const depump_parameter = -1;
    auto command = create_depump_command(park, coaster_index, &depump_parameter);
    commit_reference(command.get());
}

namespace {
constexpr std::int32_t WIDTH_TEXT_INDEX = -1;
}

Paths* Editor::park_paths() const {
    if (park == nullptr) {
        return nullptr;
    }
    return park->paths.get();
}

void Editor::refresh_path_views() {
    refresh_third_pending = true;
    obtain_views()->refresh_views();
    redraw_pending = 1;
    refresh_panels();
}

bool Editor::handle_path_texture_selection(engine::gui::ObjectEventData const* data) {
    if (filling_menu_panel) {
        return false;
    }
    select_path_texture(data->argument);
    return true;
}

bool Editor::handle_check_box_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (source->has_identifier("edit.terrain.autosmooth.checkbox")) {
        terrain_auto_smooth = data->argument != 0;
        return true;
    }
    if (source->has_identifier("edit.terrain.autopaint.checkbox")) {
        Terrain::automatic_painting = data->argument != 0;
        return true;
    }
    if (source->has_identifier("edit.scenery.addonplane.checkbox")) {
        scenery_add_on_plane = data->argument != 0;
        return true;
    }
    if (source->has_identifier("edit.coaster.hidewireframe")) {
        auto* const selected_coaster = coaster.get();
        if (selected_coaster == nullptr) {
            return true;
        }
        auto const requested = data->argument != 0;
        if (selected_coaster->hide_wireframe == requested) {
            return true;
        }
        selected_coaster->set_hide_wireframe(requested);
        refresh_coaster_state();
        return true;
    }
    if (source->has_identifier("edit.path.adjustterrain.checkbox")) {
        tool_table->texture_selection.set_adjust_terrain(park_paths(), data->argument != 0);
        refresh_path_views();
    } else if (source->has_identifier("edit.path.changewidth.checkbox")) {
        tool_table->texture_selection.change_width = data->argument != 0;
    }
    return false;
}

void Editor::show_tab_by_identifier(std::string const& identifier) {
    if (engine::string_equals(identifier, "park.tab")) {
        show_park_tab();
    } else if (engine::string_equals(identifier, "coaster.tab")) {
        show_coaster_tab();
    } else if (engine::string_equals(identifier, "track.tab")) {
        show_track_tab();
    } else if (engine::string_equals(identifier, "element.tab")) {
        show_element_tab();
    } else if (engine::string_equals(identifier, "supports.tab")) {
        show_supports_tab();
    } else if (engine::string_equals(identifier, "terrain.tab")) {
        show_terrain_tab();
    } else if (engine::string_equals(identifier, "scenery.tab")) {
        show_scenery_tab();
    } else if (engine::string_equals(identifier, "scripting.tab")) {
        show_side_window(&Editor::create_scripting_side_window, EditorSideWindowKind::scripting);
    } else if (engine::string_equals(identifier, "paths.tab")) {
        show_paths_tab();
    } else if (engine::string_equals(identifier, "importexport.tab")) {
        show_side_window(&Editor::create_import_export_side_window, EditorSideWindowKind::import_export);
    }
}

void Editor::show_side_window_tab(EditorSideWindowKind kind) {
    if (side_window_kind == kind) {
        return;
    }
    char const* identifier = nullptr;
    switch (kind) {
    case EditorSideWindowKind::track:
        identifier = "track.tab";
        break;
    case EditorSideWindowKind::element:
        identifier = "element.tab";
        break;
    case EditorSideWindowKind::supports:
        identifier = "supports.tab";
        break;
    case EditorSideWindowKind::terrain:
        identifier = "terrain.tab";
        break;
    case EditorSideWindowKind::scenery:
        identifier = "scenery.tab";
        break;
    case EditorSideWindowKind::paths:
        identifier = "paths.tab";
        break;
    default:
        return;
    }
    auto tab_view = obtain_toolbar()->find_tab_view("edit.tab.tabview");
    if (tab_view.get() != nullptr) {
        auto const count = static_cast<std::int32_t>(tab_view->child_views.size());
        for (std::int32_t index = 0; index < count; ++index) {
            if (tab_view->child_view_at(index)->has_identifier(identifier)) {
                tab_view->select_tab(index);
                break;
            }
        }
    }
    show_tab_by_identifier(identifier);
}

bool Editor::handle_tab_selection(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    auto* const view = source->as_view();
    if (view == nullptr) {
        return false;
    }
    if (toolbar_window == nullptr) {
        return false;
    }
    auto const index = data->argument;
    if (index < 0) {
        return false;
    }
    if (index >= static_cast<std::int32_t>(view->child_views.size())) {
        return false;
    }
    auto tab = view->child_view_at(index);
    if (tab.get() == nullptr) {
        return false;
    }
    show_tab_by_identifier(tab->identifier);
    return true;
}

bool Editor::handle_selection_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (source->has_identifier("edit.tab.tabview")) {
        return handle_tab_selection(source, data);
    }
    if (source->has_identifier("edit.terrain.markerarea.slider")) {
        select_marker_area(data->argument);
        return false;
    }
    if (source->has_identifier("edit.terrain.currentlayer.combobox")) {
        select_terrain_layer(data->argument);
        return false;
    }
    if (source->has_identifier("edit.coaster.currentcoaster.combobox")) {
        select_coaster_index(data->argument);
        return false;
    }
    if (source->has_identifier("edit.terrain.intensity.slider")) {
        terrain_intensity = data->argument;
        return false;
    }
    if (source->has_identifier("edit.park.initialview.combobox")) {
        if (!filling_menu_panel) {
            select_initial_view(data->argument);
        }
        return false;
    }
    if (source->has_identifier("edit.path.width.slider")) {
        if (path_width_locked) {
            return false;
        }
        set_path_width(PathWidthSource::slider, data->argument, 0.0f);
        refresh_path_views();
        return false;
    }
    if (source->has_identifier("edit.path.curvedmode.radiogroup")) {
        tool_table->texture_selection.set_curved_mode(park_paths(), data->argument != 0);
    } else if (source->has_identifier("edit.path.endmode.radiogroup")) {
        tool_table->texture_selection.set_end_mode(park_paths(), data->argument != 0);
    } else {
        return false;
    }
    if (!path_width_locked && tool_mode == EditorToolMode::bulldoze) {
        set_tool_mode(EditorToolMode::add_path);
    }
    refresh_path_views();
    return false;
}

bool Editor::handle_gui_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    auto* const editor = this;
    if (input_blocked()) {
        return false;
    }
    if (data->type > static_cast<std::uint8_t>(engine::gui::ViewEvent::menu_bar_item_selected)) {
        return false;
    }
    switch (static_cast<engine::gui::ViewEvent>(data->type)) {
    case engine::gui::ViewEvent::pressed: {
        auto* const handlers = editor->press_handlers.get();
        auto const found = handlers->find(source->identifier);
        if (found != handlers->end()) {
            found->second();
        }
        return found != handlers->end();
    }
    case engine::gui::ViewEvent::boolean_value_changed:
        return handle_check_box_event(source, data);
    case engine::gui::ViewEvent::integer_value_changed:
        return handle_selection_event(source, data);
    case engine::gui::ViewEvent::numeric_value_changed:
        if (!source->has_identifier("edit.path.width.textfield")) {
            return false;
        }
        if (path_width_locked) {
            return true;
        }
        set_path_width(PathWidthSource::text, WIDTH_TEXT_INDEX, static_cast<float>(engine::gui::object_event_number(data)));
        refresh_third_pending = true;
        obtain_views()->refresh_views();
        redraw_pending = 1;
        refresh_panels();
        return true;
    case engine::gui::ViewEvent::selection_changed:
        if (source->has_identifier("edit.path.textures.list")) {
            return handle_path_texture_selection(data);
        }
        if (!source->has_identifier("edit.path.curbstyle.list")) {
            return false;
        }
        tool_table->texture_selection.select_curb_style(park_paths(), data->argument);
        refresh_third_pending = true;
        obtain_views()->refresh_views();
        redraw_pending = 1;
        refresh_panels();
        return true;
    case engine::gui::ViewEvent::item_double_clicked:
        if (source->has_identifier("edit.path.textures.list")) {
            return handle_path_texture_selection(data);
        }
        return false;
    case engine::gui::ViewEvent::menu_bar_item_selected:
        if (source->has_identifier("menu.menubar") && data->argument == 0) {
            editor->update_recent_file_menu();
        }
        return false;
    default:
        return false;
    }
}

bool Editor::has_active_edit_reference() const {
    for (auto const& reference : pending_commands) {
        if (reference != nullptr) {
            return true;
        }
    }
    return false;
}

void Editor::refresh_after_history_step() {
    vertex_tool_vertex_index = -1;
    vertex_tool_track_index = -1;
    vertex_tool_special_track_hovered = false;
    vertex_preview_shown = false;
    auto* const object = hover_edit_object.get();
    if (object == nullptr || !object->has_draw_content()) {
        return;
    }
    object->release_draw_objects(false);
    obtain_views()->refresh_views();
    redraw_pending = 1;
    refresh_panels();
}

void Editor::gui_undo() {
    auto* const park = this->park.get();
    if (park == nullptr || has_active_edit_reference() || !park->can_undo()) {
        return;
    }
    engine::JobState job;
    this->park->undo(&job);
    refresh_after_history_step();
}

void Editor::gui_redo() {
    auto* const park = this->park.get();
    if (park == nullptr || has_active_edit_reference() || !park->can_redo()) {
        return;
    }
    engine::JobState job;
    this->park->redo(&job);
    refresh_after_history_step();
}

namespace {
constexpr std::int32_t job_message_level = 10;
}

void Editor::import_park_coasters(engine::JobState& job, engine::FilePath const& path) {
    engine::IntrusivePointer<Park> const imported_park(new Park);
    if (!imported_park->load_from_path(job, path, true, false)) {
        return;
    }
    auto const coaster_total = static_cast<std::int32_t>(imported_park->coasters.size());
    if (coaster_total == 0) {
        auto const buttons = engine::gui::MessageDialogFlag::ok | engine::gui::MessageDialogFlag::info_icon;
        engine::gui::MessageDialog::show_modal("Import Coaster", "This park does not contain any coasters", &buttons);
        return;
    }
    engine::IntrusivePointer<ImportCoasterDialog> const dialog(new ImportCoasterDialog());
    dialog->selected_index = 0;
    if (coaster_total >= 1) {
        for (std::uint64_t index = 0; index != static_cast<std::uint32_t>(coaster_total); ++index) {
            ASSERT_VECTOR_INDEX(index, imported_park->coasters.size());
            auto* const coaster = imported_park->coasters[index].get();
            auto& entry = dialog->entries.emplace_back();
            entry.name = coaster->name();
            entry.index = static_cast<std::int32_t>(index);
        }
    }
    std::sort(dialog->entries.begin(), dialog->entries.end(), ImportCoasterEntryLess{});
    if (dialog->run_modal() != engine::gui::DialogResult::accepted) {
        return;
    }
    if (dialog->selected_index == -1) {
        return;
    }
    WaitCursorScope const wait_cursor(engine::gui::is_initialized());
    auto const coaster_index = dialog->entries[dialog->selected_index].index;
    auto coaster = imported_park->retain_coaster(coaster_index);
    imported_park->remove_coaster(coaster.get());
    auto command = ImportCoasterCommand::create(park.get(), coaster.get());
    execute_command(&job, command.get());
}

void Editor::import_coaster() {
    if (park == nullptr) {
        return;
    }
    ChosenFiles chosen;
    auto loader = create_park_preview_loader(false, nullptr);
    engine::gui::FileDialogFlag const flags{};
    bool accepted = false;
    {
        engine::FilePath directory;
        accepted = choose_existing_files("Import Coaster", ".nl2park", "nolimits::browserimporttrack", &directory, "NoLimits 2 Park (*.nl2park)|*.nl2park||", &chosen.files, loader.get(), &flags);
    }
    if (!accepted) {
        return;
    }
    engine::JobState job;
    auto const* const first = chosen.files.data();
    std::string extension;
    first->get_extension(extension);
    engine::to_lower(extension);
    if (extension == ".nl2park") {
        import_park_coasters(job, *first);
    }
    engine::show_job_messages(&job, job_message_level);
}

engine::gui::Window* Editor::create_import_export_side_window() {
    auto& slot = import_export_window;
    if (slot == nullptr) {
        auto* const callback = create_event_callback(&Editor::handle_gui_event);
        engine::IntrusivePointer<engine::RefObject> callback_reference(callback);
        {
            engine::FilePath const path("base:data/gui/editor/importexport/importexportwindow.xml");
            auto loaded = engine::gui::load_window_file(path, callback, nullptr);
            slot = std::move(loaded);
        }
        if (slot == nullptr) {
            return nullptr;
        }
        fit_scroll_view_content(slot.get());
    }
    slot->set_focuses_default_view(false);
    return slot.get();
}

bool Editor::has_prefix_and_suffix(std::string const& identifier, char const* prefix, char const* suffix) {
    return engine::starts_with(identifier.c_str(), prefix) && engine::ends_with(identifier, suffix);
}

void Editor::apply_chosen_path(std::vector<engine::FilePath> const& chosen, char const* format, std::int32_t index) {
    engine::FilePath relative;
    {
        auto const base = park_file_path();
        base.relative_path_via_original(chosen.front(), relative);
    }
    std::string text;
    relative.get_text(text);
    std::array<char, 0x100> field_identifier;
    std::snprintf(field_identifier.data(), field_identifier.size(), format, index);
    {
        FlagGuard const guard(filling_instance_panel);
        panel_windows[INSTANCE_PANEL_INDEX]->set_view_string(field_identifier.data(), text.c_str());
    }
    apply_instance_panel();
}

void Editor::choose_script_parameter_file(std::int32_t index) {
    if (filling_instance_panel) {
        return;
    }
    if (park == nullptr) {
        return;
    }
    auto* const instance = park->single_selected_scene_object_instance(nullptr);
    if (index < 0 || instance == nullptr) {
        return;
    }
    auto& parameters = instance->scene_object->data.scripts.parameters;
    if (parameters.size() <= static_cast<std::uint32_t>(index)) {
        return;
    }
    std::vector<engine::FilePath> chosen;
    MultiBrowserDialog* browser = nullptr;
    {
        auto const base = park_file_path();
        browser = open_file_browser("Park Base", base, parameters[static_cast<std::uint32_t>(index)].type);
    }
    if (browser->run(&chosen, false) != engine::gui::DialogResult::accepted || chosen.empty()) {
        return;
    }
    if (panel_windows[INSTANCE_PANEL_INDEX] == nullptr) {
        return;
    }
    apply_chosen_path(chosen, "scriptparam%d.textfield", index);
}

void Editor::choose_user_texture(std::int32_t index) {
    if (filling_instance_panel) {
        return;
    }
    if (park == nullptr) {
        return;
    }
    auto* const instance = park->single_selected_scene_object_instance(nullptr);
    if (index < 0 || instance == nullptr) {
        return;
    }
    auto& slots = instance->scene_object->data.user_texture_slots;
    if (slots.size() <= static_cast<std::uint32_t>(index)) {
        return;
    }
    std::vector<engine::FilePath> chosen;
    MultiBrowserDialog* browser = nullptr;
    {
        auto const base = park_file_path();
        browser = open_texture_browser("Park Base", &base, true, true, true, true);
    }
    if (browser->run(&chosen, false) != engine::gui::DialogResult::accepted || chosen.empty()) {
        return;
    }
    engine::FilePath relative;
    {
        auto const base = park_file_path();
        base.relative_path_via_original(chosen.front(), relative);
    }
    std::string text;
    relative.get_text(text);
    std::array<char, 0x100> field_identifier;
    std::snprintf(field_identifier.data(), field_identifier.size(), "usertex%d.textfield", index);
    if (panel_windows[INSTANCE_PANEL_INDEX] == nullptr) {
        return;
    }
    {
        FlagGuard const guard(filling_instance_panel);
        panel_windows[INSTANCE_PANEL_INDEX]->set_view_string(field_identifier.data(), text.c_str());
    }
    apply_instance_panel();
}

void Editor::on_make_straight(bool two_dimensional) {
    if (park == nullptr) {
        return;
    }
    if (hover_view == nullptr) {
        return;
    }
    auto* const projection_view = hover_view->active_view;
    if (projection_view == nullptr) {
        return;
    }
    if (coaster == nullptr) {
        return;
    }
    engine::Plane<double> plane;
    if (two_dimensional && projection_view->orthogonal) {
        engine::Plane<float> view_plane;
        projection_view->view_plane(&view_plane);
        plane = {.normal = {.x = static_cast<double>(view_plane.normal.x),
                            .y = static_cast<double>(view_plane.normal.y),
                            .z = static_cast<double>(view_plane.normal.z)},
                 .offset = static_cast<double>(view_plane.offset)};
    } else if (two_dimensional) {
        plane = {.normal = {.x = 0.0, .y = -1.0, .z = 0.0}, .offset = -0.0};
    }
    std::int32_t track_index;
    std::int32_t first_vertex_index;
    std::int32_t last_vertex_index;
    if (!coaster->selected_vertex_series(&track_index, &first_vertex_index, &last_vertex_index)) {
        return;
    }
    if (coaster == nullptr) {
        return;
    }
    if (track_index < 0) {
        return;
    }
    if (track_index >= static_cast<std::int32_t>(coaster->custom_tracks.size())) {
        return;
    }
    auto* const park = this->park.get();
    auto const coaster_index = park->coaster_index(coaster.get());
    auto command = engine::IntrusivePointer<NLCommand>{new MakeStraightCommand(park, two_dimensional, &plane, coaster_index, track_index, first_vertex_index, last_vertex_index)};
    commit_reference(command.get());
}

bool Editor::is_panel_shown(engine::gui::Window const* window) {
    return window != nullptr && window->shown;
}

SceneObjectInstance* Editor::single_selected_scene_object() const {
    auto const instance_total = static_cast<std::int32_t>(park->scene_object_instances.size());
    if (instance_total < 1) {
        return nullptr;
    }
    auto const total = static_cast<std::uint64_t>(static_cast<std::uint32_t>(instance_total));
    SceneObjectInstance* found = nullptr;
    for (std::uint64_t index = 0; index != total; ++index) {
        ASSERT_VECTOR_INDEX(index, park->scene_object_instances.size());
        auto* const instance = park->scene_object_instances[index].get();
        if (!instance->pick_selected(0)) {
            continue;
        }
        if (found != nullptr) {
            return nullptr;
        }
        found = instance;
    }
    return found;
}

void Editor::update_side_window(bool wireframe_hidden, std::string& straight_text) {
    switch (side_window_kind) {
    case EditorSideWindowKind::park:
        return update_park_window();
    case EditorSideWindowKind::coaster:
        return update_coaster_window(wireframe_hidden);
    case EditorSideWindowKind::track:
        return update_track_window(straight_text);
    case EditorSideWindowKind::element:
        return update_element_window();
    case EditorSideWindowKind::supports:
        return update_supports_window();
    case EditorSideWindowKind::terrain:
        return update_terrain_window();
    case EditorSideWindowKind::scenery:
        return update_scenery_window();
    case EditorSideWindowKind::import_export:
        return update_import_export_window();
    default:
        return;
    }
}

engine::gui::Window* Editor::obtain_side_window() {
    switch (side_window_kind) {
    case EditorSideWindowKind::park:
        return create_park_side_window();
    case EditorSideWindowKind::coaster:
        return create_coaster_side_window();
    case EditorSideWindowKind::track:
        return create_track_side_window();
    case EditorSideWindowKind::element:
        return create_element_side_window();
    case EditorSideWindowKind::supports:
        return create_supports_side_window();
    case EditorSideWindowKind::terrain:
        return create_terrain_side_window();
    case EditorSideWindowKind::scenery:
        return create_scenery_side_window();
    case EditorSideWindowKind::paths:
        return create_paths_side_window();
    default:
        return nullptr;
    }
}

void Editor::apply_messages_to_object(engine::gui::Window* window, char const* identifier, EditorMessage* const* messages, std::size_t count) {
    auto object = window->find_object(identifier);
    if (object.get() == nullptr) {
        return;
    }
    for (std::size_t index = 0; index != count; ++index) {
        auto const* const message = messages[index];
        if (message == nullptr || message->satisfied) {
            continue;
        }
        object->set_disabled_message(message->text.c_str());
        object->set_enabled(false);
        return;
    }
    object->set_enabled(true);
}

void Editor::set_special_track_text(engine::gui::View* view) const {
    switch (chosen_special_track_type) {
    case SpecialTrackType::switch_track_fork:
        view->set_text("Add Fork Switch");
        return;
    case SpecialTrackType::switch_track_merge:
        view->set_text("Add Merge Switch");
        return;
    case SpecialTrackType::transfer_table:
        view->set_text("Add Transfer Table");
        return;
    case SpecialTrackType::tilt_track:
        view->set_text("Add Tilt Track");
        return;
    default:
        view->set_text("Add Special Track");
        return;
    }
}

namespace {
constexpr std::int32_t FIXED_TOOL_HINT_LIMIT = 4;

constexpr std::array<char const*, 4> PREFAB_HINTS = {"", "Click anywhere to add supports from a prefab", "Click on the terrain to add supports from a prefab",
                                                     "Click on the track to add supports from a prefab"};

constexpr std::array<char const*, 4> DEFINITION_HINTS = {"", "Click anywhere to add supports from a definition",
                                                         "Click on the terrain to add supports from a definition",
                                                         "Click on the track to add supports from a definition"};
}

void Editor::set_view_rect(engine::gui::View* view, float ui_scale) {
    auto const margin = static_cast<std::int32_t>(ui_scale + ui_scale);
    engine::gui::Rect const area = {.x = margin, .y = margin, .width = view->rect.width, .height = view->rect.height};
    view->set_rect(&area);
}

char const* Editor::tool_hint(engine::gui::View* label) {
    switch (tool_mode) {
    case EditorToolMode::rotate:
        return "Click and drag to rotate around mouse cursor";
    case EditorToolMode::set_terrain_markers:
        return "Click on terrain to select terrain markers. Change influence with scroll wheel and Cmd";
    case EditorToolMode::modify_terrain_markers:
        return "Drag to modify terrain height (Hold Option for alternate mode). Change influence with scroll wheel and Cmd";
    case EditorToolMode::paint_terrain_layer:
        return "Drag to paint texture layer. Change influence with scroll wheel and Cmd. Change intensity with scroll wheel and Shift";
    case EditorToolMode::erase_terrain_layer:
        return "Drag to erase texture layer. Change influence with scroll wheel and Cmd. Change intensity with scroll wheel and Shift";
    case EditorToolMode::add_scenery:
        return "Click to add chosen scene object";
    case EditorToolMode::start_vertex:
        return "Click to add a vertex starting a new piece of track";
    case EditorToolMode::add_vertex:
        return "Click to add a vertex at the end of a track";
    case EditorToolMode::insert_vertex:
        return "Click to add a vertex in between a piece of track";
    case EditorToolMode::add_roll:
        return "Click on a track to add a roll point";
    case EditorToolMode::add_sec_type_separator:
        return "Click on a track to add a type separator";
    case EditorToolMode::add_seg_style_separator:
        return "Click on a track to add a style separator";
    case EditorToolMode::add_four_dimensional_parameter:
        return "Click on a track to add a 4D parameter point";
    case EditorToolMode::add_track_trigger:
        return "Click on a track to add a track trigger";
    case EditorToolMode::add_special_track:
        set_special_track_text(label);
        return "";
    case EditorToolMode::add_free_node:
        return "Click anywhere to add a free floating node";
    case EditorToolMode::add_rail_node:
        return "Click on the track to add a support-connector that is tied to the track";
    case EditorToolMode::add_footer:
        return "Click on the terrain to add a footer";
    case EditorToolMode::add_beam_node:
        return "Click on a beam to add a node that will be tied to the beam";
    case EditorToolMode::add_flange:
        return "Click on a beam to add a flange";
    case EditorToolMode::add_beam:
        return "Connect two support nodes (red balls) with a beam, by dragging (holding the left mouse button) a line between them";
    case EditorToolMode::add_support_prefab: {
        auto const* const prefab = chosen_support_prefab;
        if (prefab == nullptr) {
            return "";
        }
        auto const type = static_cast<std::int64_t>(static_cast<std::int8_t>(prefab->type));
        if (static_cast<std::uint64_t>(type) >= FIXED_TOOL_HINT_LIMIT) {
            return "Internal error: unknown prefab type";
        }
        return PREFAB_HINTS[static_cast<std::size_t>(type)];
    }
    case EditorToolMode::click_paste: {
        if (path_list == nullptr || path_list->support_template == nullptr) {
            return "";
        }
        auto const type = static_cast<std::int64_t>(path_list->support_template->type);
        if (static_cast<std::uint64_t>(type) >= FIXED_TOOL_HINT_LIMIT) {
            return "Internal error: unknown definition type";
        }
        return DEFINITION_HINTS[static_cast<std::size_t>(type)];
    }
    case EditorToolMode::add_path:
        return "Left click to add. Right click to cancel. Hold Option to disable Snap-to-Path";
    case EditorToolMode::bulldoze:
        return "Left click on path to delete it";
    case EditorToolMode::change_path:
        return "Left click on path to change settings";
    case EditorToolMode::sample_path:
        return "Left click on path to take settings from it";
    default:
        return "";
    }
}

namespace {
constexpr std::size_t BUFFER_OUTLINE_OBJECT_INDEX = 5;

constexpr std::size_t FIRST_GROUP_OBJECT_INDEX = 2;

constexpr std::size_t SECOND_GROUP_OBJECT_INDEX = 3;

constexpr std::size_t THIRD_GROUP_OBJECT_INDEX = 4;

constexpr std::int32_t MAXIMUM_EDITOR_VIEWS = 4;

constexpr std::size_t PATH_PREVIEW_OBJECT_INDEX = 6;

SplineViewBit spline_view_mode_bit(SplineViewMode spline_view_mode) {
    if (spline_view_mode < SplineViewMode::spline || spline_view_mode > SplineViewMode::time_comb) {
        return {};
    }
    return static_cast<SplineViewBit>(1U << (static_cast<std::uint32_t>(spline_view_mode) - 1));
}

SplineViewBit editor_view_mask(Editor* editor) {
    auto* const views = editor->obtain_views();
    auto const view_count = views->splitter->pane_count();
    ASSERT(view_count <= MAXIMUM_EDITOR_VIEWS);
    SplineViewBit mask{};
    for (std::int32_t index = 0; index < view_count; ++index) {
        mask |= spline_view_mode_bit(views->views[static_cast<std::size_t>(index)]->view_mode.spline_view_mode);
    }
    return mask;
}
}

bool Editor::draw_path_preview(engine::JobState* job_state, Paths* paths) {
    PathOutlines outlines;
    auto const preview = paths->build_preview(job_state, &tool_table->texture_selection, &outlines);
    if (preview == nullptr) {
        return false;
    }
    auto* const mesh = preview->mesh.get();
    if (mesh == nullptr) {
        return false;
    }
    auto* const edit_object = obtain_edit_object(PATH_PREVIEW_OBJECT_INDEX);
    edit_object->reset();
    edit_object->render_layers = 0x200000;
    edit_object->set_light(&GROUP_LIGHT_DIRECTION, 0xffffffff, 0xffffffff, 0xff939393);
    edit_object->set_color(0xffb4b4b4);
    auto* const container = mesh->node_container();
    auto const triangle_count = container->face_count();
    if (triangle_count >= 1) {
        for (std::int32_t index = 0; index != triangle_count; ++index) {
            auto const* const triangle = container->face(index);
            std::array<engine::Vector3<float>, 3> corners;
            mesh->get_vertex_position(static_cast<std::uint32_t>(triangle->vertices[0]), &corners[0]);
            mesh->get_vertex_position(static_cast<std::uint32_t>(triangle->vertices[1]), &corners[1]);
            mesh->get_vertex_position(static_cast<std::uint32_t>(triangle->vertices[2]), &corners[2]);
            edit_object->add_triangle(&corners[0], &corners[1], &corners[2]);
        }
    }
    edit_object->set_color(0xffb4b4b4);
    if (tool_table->texture_selection.curved_mode &&
        paths->selection_step == PathSelectionStep::arc) {
        edit_object->add_path_arrow(paths);
    }
    edit_object->finish();
    return true;
}

void Editor::release_group_draw_objects() {
    for (auto const index : {FIRST_GROUP_OBJECT_INDEX, SECOND_GROUP_OBJECT_INDEX, THIRD_GROUP_OBJECT_INDEX}) {
        if (auto* const object = edit_objects[index].get(); object != nullptr) {
            object->release_draw_objects(false);
        }
    }
}

bool Editor::update_coaster_edit_objects(engine::IntrusivePointer<NLCoaster> const& reference) {
    auto* const coaster = reference.get();
    auto* const editor_coaster = this->coaster.get();
    auto const is_current_coaster = editor_coaster == coaster;
    EditObjectGroup group;
    EditObjectGroup* group_pointer = nullptr;
    SplineViewBit view_mask{};
    auto matched = false;
    if (is_current_coaster) {
        group.add(obtain_edit_object(FIRST_GROUP_OBJECT_INDEX));
        group.add(obtain_edit_object(SECOND_GROUP_OBJECT_INDEX));
        group.add(obtain_edit_object(THIRD_GROUP_OBJECT_INDEX));
        group.first_index = 0;
        group.end_index = group.count;
        for (std::int32_t index = 0; index < group.end_index; ++index) {
            group.objects[static_cast<std::size_t>(index)]->reset();
        }
        for (auto index = group.first_index; index < group.end_index; ++index) {
            group.objects[static_cast<std::size_t>(index)]->set_light(&GROUP_LIGHT_DIRECTION, 0xffffffff, 0xffffffff, 0xff939393);
        }
        view_mask = editor_view_mask(this);
        group_pointer = &group;
        matched = true;
    } else if (coaster->hide_wireframe) {
        coaster->refresh_intern();
        return false;
    }
    CountSelectedPickObjectIterator visitor;
    if (park != nullptr) {
        park->apply_visitor(PickVisitMode::every_pick, &visitor);
    }
    coaster->update_edit_objects(group_pointer, hovered_pick_object, hovered_pick_index, &view_mask, visitor.selected_count,
                                 coaster == this->coaster.get());
    if (editor_coaster == coaster) {
        for (auto index = group.first_index; index < group.end_index; ++index) {
            group.objects[static_cast<std::size_t>(index)]->finish();
        }
    }
    return matched;
}

EditObject* Editor::obtain_edit_object(std::size_t index) {
    if (edit_objects[index] == nullptr) {
        edit_objects[index] = std::make_unique<EditObject>();
    }
    return edit_objects[index].get();
}

void Editor::update_first_panel() {
    auto* park = this->park.get();
    if (park != nullptr) {
        if (!park->changes_enabled) {
            return;
        }
        auto const coaster_count = static_cast<std::int32_t>(park->coasters.size());
        if (coaster_count >= 1) {
            auto matched = false;
            for (std::int32_t index = 0; index != coaster_count; ++index) {
                auto reference = park->retain_coaster(index);
                auto* const coaster = reference.get();
                if (coaster->frozen || !coaster->built) {
                    continue;
                }
                if (update_coaster_edit_objects(reference)) {
                    matched = true;
                }
            }
            if (matched) {
                return;
            }
        }
        park = this->park.get();
        if (park != nullptr && !park->changes_enabled) {
            return;
        }
    }
    release_group_draw_objects();
}

void Editor::update_third_panel() {
    engine::JobState job_state;
    auto* const park = this->park.get();
    if (park != nullptr) {
        auto* const paths = park->path_collection();
        if (paths->selection_step >= PathSelectionStep::started && draw_path_preview(&job_state, paths)) {
            return;
        }
    }
    if (auto* const object = edit_objects[PATH_PREVIEW_OBJECT_INDEX].get(); object != nullptr) {
        object->release_draw_objects(false);
    }
}

void Editor::update_second_panel() {
    if (park == nullptr || beam_start_handle == nullptr) {
        if (auto* const object = edit_objects[BUFFER_OUTLINE_OBJECT_INDEX].get(); object != nullptr) {
            object->release_draw_objects(false);
        }
        return;
    }
    auto* const object = obtain_edit_object(BUFFER_OUTLINE_OBJECT_INDEX);
    object->reset();
    object->bind_pick(nullptr, 0, false, true, false);
    object->pick.distance = 0.0;
    object->pick.depth_offset = 0.0f;
    object->new_draw_object_pending = false;
    object->clear_blend_state();
    object->ordered_registry_pending = false;
    object->current_draw_object = nullptr;
    object->set_color(0xff0000ff);
    object->add_line(&first_buffer_corner, &second_buffer_corner);
    object->finish();
}

namespace {
constexpr std::uint64_t EXTRACT_PROGRESS_STEP = 1;

constexpr std::uint8_t recent_parks_mode = 0;
}

void Editor::file_extract_package() {
    auto* const park = this->park.get();
    if (park == nullptr || park_package == nullptr) {
        return;
    }
    engine::FilePath path;
    engine::IntrusivePointer<ExtractPackageDialog> const dialog(new ExtractPackageDialog());
    park->park_file().get_file_name(path.text);
    path.remove_extension();
    dialog->park_name = path.text;
    dialog->park_path.assign(default_browser_directory());
    if (dialog->run_modal() == engine::gui::DialogResult::accepted) {
        engine::JobState job;
        auto extracted = false;
        {
            InputBlockScope const input_block;
            WaitCursorScope const wait_cursor(engine::gui::is_initialized());
            engine::set_job_status(job, "Extract Package", engine::JobStatusStyle::plain);
            auto step = job.begin_progress_step(2);
            step.set(EXTRACT_PROGRESS_STEP, "Extract Package");
            dialog->park_file_path(&path);
            extracted = ParkPackage::extract(job, park_package->package_path, path);
            step.set(EXTRACT_PROGRESS_STEP, "Open Park File");
            if (extracted) {
                load_park(job, path);
            }
            job.close_progress();
        }
        engine::show_job_messages(&job, job_message_level);
        if (!extracted) {
            obtain_views()->refresh_views();
            refresh_menu_pending = true;
            redraw_pending = 1;
            refresh_panels();
        }
    }
}

void Editor::write_chosen_package(engine::JobState& job, PackageBuilderReference& builder, engine::FilePath const& chosen) {
    InputBlockScope const input_block;
    WaitCursorScope const wait_cursor(engine::gui::is_initialized());
    engine::set_job_status(job, "Save Package", engine::JobStatusStyle::plain);
    auto step = job.begin_progress_step(10);
    step.set(1, "Saving Park File");
    auto saved = true;
    if (is_park_modified() && !park->park_file().text.empty()) {
        saved = save_editor_park(&job, park.get(), true);
        if (saved) {
            show_save_notice();
        }
    }
    step.set(9, "Saving Package");
    if (saved && builder.write(&job, &chosen)) {
        std::uint8_t const mode = recent_parks_mode;
        obtain_park_browser(&mode)->add_recent_path(chosen);
    }
    job.close_progress();
}

void Editor::choose_and_write_package(engine::JobState& job, PackageBuilderReference& builder) {
    engine::IntrusivePointer<SavePackageAdditionalFilesDialog> additional;
    {
        auto const current = park_file_path();
        additional.reset(new SavePackageAdditionalFilesDialog(current));
    }
    auto const count = builder.file_count();
    for (std::size_t index = 0; index != count; ++index) {
        additional->detected_files.emplace_back(*builder.file_at(index));
    }
    if (additional->run_modal() == engine::gui::DialogResult::accepted) {
        for (auto const& file : additional->chosen_files) {
            builder.add_additional_file(&file);
        }
        engine::FilePath initial;
        park->park_file().get_file_name(initial.text);
        initial.remove_extension();
        initial.append(".nl2pkg");
        auto loader = create_park_preview_loader(false, nullptr);
        engine::FilePath chosen;
        if (choose_file("Save Park As Package", ".nl2pkg", "nolimits::browsepackage", &initial, "NoLimits 2 Package file (*.nl2pkg)|*.nl2pkg||", &chosen, loader.get())) {
            write_chosen_package(job, builder, chosen);
        }
        engine::show_job_messages(&job, job_message_level);
    }
}

void Editor::collect_and_write_package() {
    engine::JobState job;
    PackageBuilderReference builder;
    auto* const park = this->park.get();
    {
        auto const current = park_file_path();
        builder.collect(&job, park, &current, &this->park->park_file());
    }
    engine::show_job_messages(&job, job_message_level);
    job.clear_messages();
    if (builder.has_errors()) {
        auto const buttons = engine::gui::MessageDialogFlag::ok | engine::gui::MessageDialogFlag::error_icon;
        engine::gui::MessageDialog::show_modal("Error", "Cannot save package. Please correct the previous errors first.", &buttons);
    } else {
        choose_and_write_package(job, builder);
    }
}

void Editor::file_save_package() {
    auto* const park = this->park.get();
    if (park == nullptr) {
        return;
    }
    auto* const coaster = this->coaster.get();
    park->set_selected_coaster_index(coaster != nullptr ? park->coaster_index(coaster) : NO_COASTER_INDEX);
    collect_and_write_package();
    refresh_menu_pending = true;
    refresh_panels();
}

bool Editor::coaster_selection_available() const {
    auto const* const park = this->park.get();
    if (park == nullptr) {
        return false;
    }
    if (static_cast<std::int32_t>(park->coasters.size()) < 1) {
        return false;
    }
    return coaster != nullptr;
}

void Editor::set_history_item(engine::gui::MenuItem* item, char const* plain_text, char const* prefix, bool (CommandReceiver::*available)() const,
                                char const* (CommandReceiver::*name)() const) {
    auto* const park = this->park.get();
    if (park == nullptr || !(park->*available)()) {
        item->set_text(plain_text);
        item->enabled = false;
        return;
    }
    std::string text(prefix);
    text.append((park->*name)());
    item->set_text_from_string(&text);
    item->enabled = true;
}

void Editor::update_undo_redo_menu() {
    auto* const toolbar = obtain_toolbar();
    auto menu_bar = toolbar->find_menu_bar_view("menu.menubar");
    if (menu_bar.get() == nullptr) {
        return;
    }
    auto item = menu_bar->find_menu_item("gui.undo");
    if (item.get() != nullptr) {
        set_history_item(item.get(), "Undo", "Undo ", &CommandReceiver::can_undo, &CommandReceiver::undo_name);
    }
    item = menu_bar->find_menu_item("gui.redo");
    if (item.get() != nullptr) {
        set_history_item(item.get(), "Redo", "Redo ", &CommandReceiver::can_redo, &CommandReceiver::redo_name);
    }
}

void Editor::update_copy_paste_menu(bool scene_objects_selected, bool supports_selected) {
    auto const clipboard_state = message(EditorMessageIndex::clipboard_empty).satisfied;
    auto* const toolbar = obtain_toolbar();
    auto menu_bar = toolbar->find_menu_bar_view("menu.menubar");
    if (menu_bar.get() == nullptr) {
        return;
    }
    auto item = menu_bar->find_menu_item("gui.copy");
    if (item.get() != nullptr) {
        item->enabled = scene_objects_selected || supports_selected;
    }
    item = menu_bar->find_menu_item("gui.paste");
    if (item.get() != nullptr) {
        item->enabled = clipboard_state;
    }
}

void Editor::update_vertex_panel() {
    FlagGuard guard(filling_vertex_panel);
    auto* const panel = panel_windows[2].get();
    if (panel == nullptr) {
        return;
    }
    auto several = false;
    NLVertex* vertex = nullptr;
    char const* message = "None selected";
    if (coaster != nullptr) {
        vertex = coaster->selected_vertex(&several);
        if (several) {
            message = "Multiple selected";
        } else if (vertex != nullptr) {
            message = nullptr;
        }
    }
    if (message != nullptr) {
        panel->set_view_text("message.label", message);
    }
    panel->set_view_visible("message.label", message != nullptr);
    auto locked = false;
    auto strict = false;
    engine::Vector3<double> position{};
    double weight = 1.0;
    if (vertex != nullptr) {
        position = vertex->position;
        weight = vertex->weight;
        locked = vertex->locked;
        if (vertex->strict) {
            auto* const owner_track = vertex->owner_track;
            strict = owner_track->is_free_vertex(owner_track->vertex_index(vertex));
        }
    }
    panel->set_view_boolean("locked.checkbox", locked);
    panel->set_view_boolean("strict.checkbox", strict);
    panel->set_view_numeric("posx.textfield", current_length_to_unit(position.x));
    panel->set_view_numeric("posy.textfield", current_length_to_unit(position.y));
    panel->set_view_numeric("posz.textfield", current_length_to_unit(position.z));
    panel->set_view_numeric("weight.textfield", weight);
    panel->set_view_numeric("weight.slider", vertex_weight_slider_value(weight));
    panel->set_view_text("posxunit.label", current_length_unit_name());
    panel->set_view_text("posyunit.label", current_length_unit_name());
    panel->set_view_text("poszunit.label", current_length_unit_name());
}

void Editor::update_roll_panel() {
    FlagGuard guard(filling_roll_panel);
    auto* const panel = panel_windows[3].get();
    if (panel == nullptr) {
        return;
    }
    auto several = false;
    RollPoint* roll_point = nullptr;
    if (coaster != nullptr) {
        roll_point = coaster->selected_roll_point(&several);
    }
    panel->set_view_visible("message.label", true);
    if (several) {
        panel->set_view_text("message.label", "Multiple selected");
    } else if (roll_point == nullptr) {
        panel->set_view_text("message.label", "None selected");
    } else {
        std::string description;
        roll_point->description_text(&description);
        panel->set_view_text_string("message.label", &description);
    }
    double angle = 0.0;
    auto vertical = false;
    auto strict = false;
    if (roll_point != nullptr) {
        angle = roll_point->angle_in_degrees;
        vertical = roll_point->vertical != 0;
        strict = roll_point->strict != 0;
    }
    panel->set_view_numeric("angle.textfield", angle);
    panel->set_view_boolean("xyplane.checkbox", vertical);
    panel->set_view_boolean("strict.checkbox", strict);
}

void Editor::update_parameter_panel() {
    FlagGuard guard(filling_parameter_panel);
    auto* const panel = panel_windows[4].get();
    if (panel == nullptr) {
        return;
    }
    auto several = false;
    NL4DParameterPoint* parameter_point = nullptr;
    char const* message = "None selected";
    if (coaster != nullptr) {
        parameter_point = coaster->selected_four_dimensional_parameter_point(&several);
        if (several) {
            message = "Multiple selected";
        } else if (parameter_point != nullptr) {
            message = nullptr;
        }
    }
    if (message != nullptr) {
        panel->set_view_text("message.label", message);
    }
    panel->set_view_visible("message.label", message != nullptr);
    double parameter = 0.0;
    if (parameter_point != nullptr) {
        parameter = parameter_point->parameter;
    }
    panel->set_view_numeric("param.textfield", parameter);
}

void Editor::update_trigger_panel(bool preserves_input) {
    FlagGuard guard(filling_trigger_panel);
    auto* const panel = panel_windows[5].get();
    if (panel == nullptr) {
        return;
    }
    auto several = false;
    std::string path;
    std::string entity_text;
    TrackTriggerPoint* trigger_point = nullptr;
    auto message_done = false;
    if (coaster_selection_available()) {
        trigger_point = coaster->selected_track_trigger_point(&several);
        if (several) {
            panel->set_view_visible("message.label", true);
            panel->set_view_text("message.label", "Multiple selected");
            message_done = true;
        } else if (trigger_point != nullptr) {
            trigger_point->description_text(&path);
            panel->set_view_visible("message.label", true);
            panel->set_view_text_string("message.label", &path);
            message_done = true;
        }
    }
    if (!message_done) {
        panel->set_view_visible("message.label", true);
        panel->set_view_text("message.label", "None selected");
    }
    if (coaster == nullptr || trigger_point == nullptr) {
        panel->set_view_string("name.textfield", "");
        panel->set_view_text("entityname.label", "");
        panel->set_view_integer("trainevent.combobox", 0);
        return;
    }
    auto* const trigger = trigger_point->trigger.get();
    if (!preserves_input) {
        panel->set_view_string("name.textfield", trigger->name().c_str());
        panel->set_view_integer("trainevent.combobox", static_cast<std::int32_t>(trigger_point->trigger_type));
    }
    if (!trigger->name(&path)) {
        panel->set_view_text("entityname.label", "");
        return;
    }
    entity_text.assign("Entity-Name will be '");
    entity_text.append(path.data(), path.size());
    entity_text.push_back('\'');
    panel->set_view_text_string("entityname.label", &entity_text);
}

void Editor::update_free_node_panel() {
    auto* const panel = panel_windows[10].get();
    if (panel == nullptr) {
        return;
    }
    FlagGuard first_guard(filling_support_panels);
    FlagGuard second_guard(filling_free_node_panel);
    engine::Vector3<double> position{};
    auto selected = false;
    char const* message = "";
    if (coaster != nullptr) {
        auto const pick = coaster->selected_pick_object();
        SupportNode const* free_nodes = nullptr;
        SupportFreeNode const* free_node = nullptr;
        auto* const object = pick.object;
        if (object != nullptr) {
            free_nodes = object->query_as_node();
            if (free_nodes != nullptr) {
                free_node = free_nodes->query_as_free_node();
            }
        }
        if (pick.several) {
            message = "Multiple Selected";
        } else if (free_node != nullptr) {
            position.x = static_cast<double>(free_node->free_position.x);
            position.y = static_cast<double>(free_node->free_position.y);
            position.z = static_cast<double>(free_node->free_position.z);
            selected = true;
            message = "Free Node Selected";
        }
    }
    panel->set_view_text("message.label", message);
    panel->set_view_numeric("posx.textfield", current_length_to_unit(position.x));
    panel->set_view_enabled("posx.textfield", selected);
    panel->set_view_numeric("posy.textfield", current_length_to_unit(position.y));
    panel->set_view_enabled("posy.textfield", selected);
    panel->set_view_numeric("posz.textfield", current_length_to_unit(position.z));
    panel->set_view_enabled("posz.textfield", selected);
}

void Editor::execute_command(engine::JobState* job, NLCommand* command) {
    if (command == nullptr || park == nullptr) {
        return;
    }
    park->execute(job, command);
}

void Editor::begin_command_group(engine::JobState* job) {
    if (park == nullptr) {
        return;
    }
    park->begin_undo_group(job);
    ++command_group_depth;
}

void Editor::end_command_group(engine::JobState* job, char const* name) {
    if (park == nullptr) {
        return;
    }
    park->end_undo_group(job, name);
    if (command_group_depth == 0) {
        return;
    }
    --command_group_depth;
    refresh_view_pending = true;
    refresh_second_pending = true;
    refresh_first_pending = true;
    refresh_third_pending = true;
    refresh_menu_pending = true;
    obtain_views()->refresh_views();
    redraw_pending = 1;
    refresh_panels();
}

void Editor::park_settings() {
    if (park == nullptr) {
        return;
    }
    engine::JobState job;
    engine::IntrusivePointer<NLCommand> const command{new ParkSettingsCommand(park.get(), park_package == nullptr)};
    execute_command(&job, command.get());
}

void Editor::paste() {
    if (park == nullptr) {
        return;
    }
    for (auto const& reference : pending_commands) {
        if (reference != nullptr) {
            return;
        }
    }
    if (path_list == nullptr) {
        return;
    }
    engine::JobState job;
    auto const* const view = static_cast<EditView const*>(active_edit_view.get());
    auto const local = view != nullptr && view->view_mode.local != 0;
    auto step = settings_instance()->snap_distance;
    if (step == 0.0) {
        step = unit_system().get()->length_from_unit(1.0);
    }
    accumulated_paste_offset = step + accumulated_paste_offset;
    path_list->paste_with_offset(&job, this, park.get(), coaster.get(), local, static_cast<float>(accumulated_paste_offset));
    refresh_view_pending = true;
    refresh_second_pending = true;
    refresh_first_pending = true;
    refresh_third_pending = true;
    obtain_views()->refresh_views();
    refresh_menu_pending = true;
    redraw_pending = 1;
    refresh_panels();
}

PathTextureSelection const* Editor::path_selection() {
    return &tool_table->texture_selection;
}

void Editor::add_path_tool_button(EditView* edit_view, engine::gui::Point const*, std::int32_t action) {
    auto* const park = this->park.get();
    if (park == nullptr || action == 0) {
        return;
    }
    if (!confirm_view_display(edit_view, EditViewLayer::paths, false)) {
        return;
    }
    auto* const paths = park->path_collection();
    auto const* const selection = path_selection();
    auto const curved = selection->curved_mode;
    auto const step = paths->selection_step;
    auto const creates = curved ? step >= PathSelectionStep::arc_confirmed : step >= PathSelectionStep::ended;
    if (creates) {
        PathData data;
        if (!paths->build_path_data(selection, &data)) {
            return;
        }
        auto const command = AddPathCommand::create(this->park.get(), &data);
        if (command == nullptr) {
            return;
        }
        commit_reference(command.get());
        refresh_third_pending = true;
        obtain_views()->refresh_views();
        redraw_pending = 1;
        refresh_panels();
        return;
    }
    if (curved && step >= PathSelectionStep::ended) {
        if (step == PathSelectionStep::ended) {
            paths->begin_path_end();
        } else {
            paths->confirm_arc(selection);
        }
    } else {
        if (step != PathSelectionStep::started) {
            return;
        }
        paths->begin_path_end();
    }
    refresh_third_pending = true;
    obtain_views()->refresh_views();
    redraw_pending = 1;
    refresh_panels();
}

void Editor::add_path_tool_moved(EditView* edit_view, engine::gui::Point const* point) {
    auto* const park = this->park.get();
    if (park == nullptr) {
        return;
    }
    auto* const paths = park->path_collection();
    auto const snap_to_path = !engine::is_key_pressed(engine::KeyCode::alt);
    auto on_path = false;
    double angle = 0.0;
    auto const snap_enabled = edit_view->view_mode.snap;
    auto const* const selection = path_selection();
    engine::Vector3<double> cursor;
    if (!paths->pick_path_cursor(selection, edit_view, point, snap_to_path, snap_enabled != 0, &cursor, &on_path, &angle)) {
        paths->clear_selection();
    } else {
        second_buffer_corner = {.x = static_cast<float>(cursor.x), .y = static_cast<float>(cursor.y), .z = static_cast<float>(cursor.z)};
        auto const step = paths->selection_step;
        if (step < PathSelectionStep::ended) {
            paths->start_path_selection(&cursor);
        } else if (selection->curved_mode && step < PathSelectionStep::arc_confirmed) {
            if (on_path) {
                paths->set_arc_angle(selection, angle);
            } else {
                if (snap_enabled != 0) {
                    paths->snap_arc_cursor(cursor);
                }
                paths->update_arc_selection(path_selection(), &cursor);
            }
        } else {
            paths->set_path_end(selection, &cursor);
        }
        update_mode_hint(EditorModeHint::cursor_position | EditorModeHint::unsnapped_cursor, ~0ull, false, nullptr, false, nullptr, false, nullptr);
    }
    obtain_views()->refresh_views();
    redraw_pending = 1;
    refresh_third_pending = true;
    refresh_panels();
}

namespace {
engine::nlvm::MethodReference const& plugin_main_method() {
    static engine::nlvm::MethodReference const method("main", "()V");
    return method;
}
}

void Editor::execute_plugin() {
    engine::log_notice("Execute Plugin..\n");
    Script script;
    engine::JobState job;
    std::vector<engine::FilePath> files;
    MultiBrowserDialog* browser = nullptr;
    {
        engine::FilePath const base;
        browser = open_script_browser(true, nullptr, base, false);
    }
    browser->select_library_path("Scripts/Editor Plugins");
    if (browser->run(&files, false) != engine::gui::DialogResult::accepted || files.empty()) {
        return;
    }
    if (!script.load_file(&job, files.data())) {
        return;
    }
    ScriptRunner runner(false, false, &engine::application_directory());
    engine::IntrusivePointer<engine::nlvm::VMState> state;
    {
        engine::ColladaTimer const timer("compile time", 1, engine::LogLevel::notice);
        state = runner.create_script_state(&job, &script, false);
    }
    job.log_files();
    if (state == nullptr) {
        return;
    }
    auto const& method = plugin_main_method();
    std::vector<engine::IntrusivePointer<engine::nlvm::VirtualMachine>> queue;
    auto* const machine = state->virtual_machine;
    engine::log_notice("Executing Plugin...\n");
    auto const start = static_cast<std::uint32_t>(engine::System::milliseconds());
    auto& mutex = machine->run_mutex;
    mutex.lock();
    state->begin_call(&method);
    mutex.unlock();
    while (script_runner_run(&runner, queue, 1, nullptr, ScriptRunSelection::all, 0)) {
    }
    auto const elapsed = static_cast<std::uint32_t>(engine::System::milliseconds()) - start;
    engine::log_notice("Execution time: %dms\n", static_cast<std::int32_t>(elapsed));
    runner.release_state(state);
}

namespace {
PreferencesLimitsAndSpeeds limits_and_speeds_from_settings(Settings const& settings) {
    return {
        .positive_vertical_red_limit = settings.positive_vertical_g_force_red_limit,
        .positive_vertical_yellow_limit = settings.positive_vertical_g_force_yellow_limit,
        .positive_vertical_green_limit = settings.positive_vertical_g_force_green_limit,
        .negative_vertical_green_limit = settings.negative_vertical_g_force_green_limit,
        .negative_vertical_yellow_limit = settings.negative_vertical_g_force_yellow_limit,
        .negative_vertical_red_limit = settings.negative_vertical_g_force_red_limit,
        .lateral_red_limit = settings.lateral_g_force_red_limit,
        .lateral_yellow_limit = settings.lateral_g_force_yellow_limit,
        .lateral_green_limit = settings.lateral_g_force_green_limit,
        .radius_comb_size = settings.radius_comb_size,
        .speed_comb_size = settings.speed_comb_size,
        .vertical_comb_size = settings.vertical_g_force_comb_size,
        .horizontal_comb_size = settings.horizontal_g_force_comb_size,
        .time_comb_size = settings.time_comb_size,
        .fly_speeds = {settings.fly_speed, settings.fast_fly_speed, settings.slow_fly_speed},
        .smooth_g_force_colors = settings.smooth_g_force_colors,
    };
}

void apply_limits_and_speeds(Settings& settings, PreferencesLimitsAndSpeeds const& limits) {
    settings.positive_vertical_g_force_red_limit = limits.positive_vertical_red_limit;
    settings.positive_vertical_g_force_yellow_limit = limits.positive_vertical_yellow_limit;
    settings.positive_vertical_g_force_green_limit = limits.positive_vertical_green_limit;
    settings.negative_vertical_g_force_green_limit = limits.negative_vertical_green_limit;
    settings.negative_vertical_g_force_yellow_limit = limits.negative_vertical_yellow_limit;
    settings.negative_vertical_g_force_red_limit = limits.negative_vertical_red_limit;
    settings.lateral_g_force_red_limit = limits.lateral_red_limit;
    settings.lateral_g_force_yellow_limit = limits.lateral_yellow_limit;
    settings.lateral_g_force_green_limit = limits.lateral_green_limit;
    settings.radius_comb_size = limits.radius_comb_size;
    settings.speed_comb_size = limits.speed_comb_size;
    settings.vertical_g_force_comb_size = limits.vertical_comb_size;
    settings.horizontal_g_force_comb_size = limits.horizontal_comb_size;
    settings.time_comb_size = limits.time_comb_size;
    settings.fly_speed = limits.fly_speeds[0];
    settings.fast_fly_speed = limits.fly_speeds[1];
    settings.slow_fly_speed = limits.fly_speeds[2];
    settings.smooth_g_force_colors = limits.smooth_g_force_colors;
}
}

void Editor::file_preferences() {
    engine::IntrusivePointer<EditorPreferencesDialog> const created(new EditorPreferencesDialog());
    auto* const settings = settings_instance();
    if (settings->splitter_mode > engine::gui::SplitterMode::quad) {
        settings->splitter_mode = engine::gui::SplitterMode::single;
    }
    created->mouse_wheel_mode = settings->mouse_wheel_mode;
    created->splitter_mode = static_cast<std::uint8_t>(settings->splitter_mode);
    created->picking_area = settings->picking_area;
    created->undo_levels = settings->undo_levels;
    created->grid_size = settings->grid_size;
    created->editor_background_color = settings->editor_background_color;
    created->minimum_vertex_distances = {settings->formula_element_minimum_vertex_distance, settings->force_vector_minimum_vertex_distance};
    created->limits_and_speeds = limits_and_speeds_from_settings(*settings);
    auto const result = created->run_modal();
    if (result == engine::gui::DialogResult::accepted) {
        settings->picking_area = created->picking_area;
        if (created->undo_levels != settings->undo_levels) {
            settings->undo_levels = created->undo_levels;
            if (park.get() != nullptr) {
                park->set_maximum_undo_levels(static_cast<std::size_t>(settings->undo_levels));
            }
        }
        settings->grid_size = created->grid_size;
        settings->formula_element_minimum_vertex_distance = created->minimum_vertex_distances[0];
        settings->force_vector_minimum_vertex_distance = created->minimum_vertex_distances[1];
        apply_limits_and_speeds(*settings, created->limits_and_speeds);
        settings->enforce_g_force_limit_order();
        if (auto const chosen = static_cast<engine::gui::SplitterMode>(created->splitter_mode); chosen != settings->splitter_mode) {
            settings->splitter_mode = chosen;
            create_menu();
        }
        settings->mouse_wheel_mode = created->mouse_wheel_mode;
        settings->editor_background_color = created->editor_background_color;
        settings->editor_background_color.set_alpha(0xff);
    }
    refresh_view_pending = true;
    refresh_second_pending = true;
    refresh_first_pending = true;
    refresh_third_pending = true;
    obtain_views()->refresh_views();
    redraw_pending = 1;
    refresh_panels();
}

std::int32_t Editor::profile_index(std::vector<EditorProfileEntry> const& entries, std::vector<EditorColorSourceRemap> const& remaps,
                                     std::uint32_t value) {
    std::uint32_t mapped = value;
    for (auto const& remap : remaps) {
        if (remap.from == value) {
            mapped = remap.to;
            break;
        }
    }
    if (entries.begin() == entries.end()) {
        return -1;
    }
    std::int32_t index = 0;
    for (auto const& entry : entries) {
        if ((entry.type & 0xffU) == mapped) {
            return index;
        }
        ++index;
    }
    index = 0;
    for (auto const& entry : entries) {
        if ((entry.type >> 8) != 0) {
            return index;
        }
        ++index;
    }
    return -1;
}

std::int32_t Editor::support_layout_index(std::vector<EditorProfileOption> const& entries, std::vector<EditorSupportLayoutRemap> const& remaps,
                                            std::int32_t value) {
    std::int32_t mapped = value;
    for (auto const& remap : remaps) {
        if (remap.from == value) {
            mapped = remap.to;
            break;
        }
    }
    if (entries.begin() == entries.end()) {
        return -1;
    }
    std::int32_t index = 0;
    for (auto const& entry : entries) {
        if (entry.type == mapped) {
            return index;
        }
        ++index;
    }
    index = 0;
    for (auto const& entry : entries) {
        if (entry.fallback) {
            return index;
        }
        ++index;
    }
    return -1;
}

namespace {
void add_profile(std::vector<EditorProfileEntry>& list, char const* name, std::uint16_t type) {
    auto& entry = list.emplace_back();
    entry.name.assign(name);
    entry.type = type;
}

void add_option(std::vector<EditorProfileOption>& list, char const* name, std::int32_t type, bool fallback) {
    auto& entry = list.emplace_back();
    entry.name.assign(name);
    entry.type = type;
    entry.fallback = fallback;
}
}

void Editor::populate_profile_lists() {
    auto& lists = profile_lists;
    add_profile(lists.beam_profiles, "Steel Square", 0x100);
    add_profile(lists.beam_profiles, "Steel Round", 0x1);
    add_profile(lists.beam_profiles, "Wood Square", 0x2);
    add_profile(lists.beam_profiles, "Wood Round", 0x3);
    add_profile(lists.beam_styles, "Simple", 0x100);
    add_profile(lists.beam_styles, "Extended A", 0x1);
    add_profile(lists.beam_styles, "Extended B", 0x2);
    add_profile(lists.color_sources, "Custom Color", 0x0);
    add_profile(lists.color_sources, "Support Color", 0x101);
    add_profile(lists.color_sources, "Handrails Color", 0x2);
    add_profile(lists.color_sources, "Catwalk Color", 0x3);
    add_profile(lists.color_sources, "Spine Color", 0x4);
    add_profile(lists.color_sources, "No-Paint Metal", 0x5);
    add_option(lists.support_layouts, "Track Default", 0x2, false);
    add_option(lists.support_layouts, "Simple", 0x0, true);
    add_option(lists.support_layouts, "Corkscrew Straight Down", 0x103, false);
    add_option(lists.support_layouts, "Twisted Straight Down", 0x100, false);
    add_option(lists.support_layouts, "Twisted Horizontal", 0x101, false);
    add_option(lists.support_layouts, "Twisted Vertical", 0x102, false);
    add_option(lists.support_layouts, "4D Horizontal", 0x104, false);
    add_option(lists.support_layouts, "4D Vertical", 0x105, false);
    add_option(lists.support_layouts, "4D Aligned", 0x106, false);
    add_option(lists.support_layouts, "4D Special Aligned", 0x107, false);
    add_option(lists.support_layouts, "4D Special Horizontal", 0x10f, false);
    add_option(lists.support_layouts, "Suspended Horizontal", 0x108, false);
    add_option(lists.support_layouts, "Suspended Vertical", 0x109, false);
    add_profile(lists.beam_node_types, "Standard Node", 0x100);
    add_profile(lists.beam_node_types, "Flange", 0x1);
    add_profile(lists.beam_node_types, "Small Nuts", 0x2);
    add_profile(lists.beam_node_types, "Medium Nuts", 0x3);
    add_profile(lists.beam_node_types, "Ledger Nuts Normal", 0x4);
    add_profile(lists.beam_node_types, "Ledger Nuts Special", 0x5);
    add_profile(lists.beam_node_types, "Ledger Bolts Special", 0x6);
}

namespace {
constexpr std::size_t RECENT_IDENTIFIER_CAPACITY = 100;

engine::gui::MenuItem* create_constructed_menu_item() {
    return new engine::gui::MenuItem();
}
}

void Editor::open_recent_park(std::int32_t index) {
    std::uint8_t const mode = 0;
    auto* const browser = obtain_park_browser(&mode);
    if (index < 0 || index >= browser->recent_path_count()) {
        return;
    }
    engine::FilePath path;
    browser->get_recent_path(index, path);
    engine::JobState job;
    if (confirm_close(&job)) {
        open_park_in_editor(nullptr, &job, &path);
    }
    engine::show_job_messages(&job, job_message_level);
}

void Editor::update_recent_file_menu() {
    auto* const window = obtain_toolbar();
    if (window == nullptr) {
        return;
    }
    std::uint8_t const mode = 0;
    auto* const browser = obtain_park_browser(&mode);
    if (browser == nullptr) {
        return;
    }
    auto& missing = message(EditorMessageIndex::recent_file_missing);
    missing.satisfied = browser->recent_path_count() > 0;
    std::array<EditorMessage*, 1> const messages = {&missing};
    apply_messages_to_object(window, "edit.file.openrecent", messages.data(), messages.size());
    auto menu_bar = window->find_menu_bar_view("menu.menubar");
    if (menu_bar.get() == nullptr) {
        return;
    }
    auto recent_item = menu_bar->find_menu_item("edit.file.openrecent");
    if (recent_item.get() == nullptr) {
        return;
    }
    auto* const submenu = recent_item->as_menu_item_menu();
    if (submenu == nullptr) {
        return;
    }
    submenu->remove_all_items();
    if (!submenu->enabled) {
        return;
    }
    std::string description;
    engine::FilePath recent_path;
    engine::FilePath scratch;
    std::string directory_text;
    auto const count = browser->recent_path_count();
    for (std::int32_t index = 0; index < count; ++index) {
        browser->get_recent_path(index, recent_path);
        if (!browser->file_filters_match(recent_path)) {
            continue;
        }
        engine::IntrusivePointer<engine::gui::MenuItem> item{create_constructed_menu_item()};
        recent_path.get_file_name(scratch.text);
        description.clear();
        scratch.get_text(description);
        description.append(" (");
        scratch.assign(recent_path);
        scratch.reduce_to_directory();
        scratch.get_text(directory_text);
        description.append(directory_text.data(), directory_text.size());
        description.push_back(')');
        item->set_text_from_string(&description);
        std::array<char, RECENT_IDENTIFIER_CAPACITY> identifier;
        std::snprintf(identifier.data(), identifier.size(), "edit.file.openrecent%d", index);
        item->as_gui_object()->set_identifier(identifier.data());
        if (press_handlers->find(std::string(identifier.data())) == press_handlers->end()) {
            engine::gui::Dialog::add_press_handler(*press_handlers, identifier.data(), [this, index] { open_recent_park(index); });
        }
        submenu->add_item(item.get());
    }
    submenu->add_separator();
    engine::IntrusivePointer<engine::gui::MenuItem> clear{create_constructed_menu_item()};
    clear->set_text_and_identifier("Clear Menu", "edit.file.clearrecent");
    submenu->add_item(clear.get());
}

namespace {
constexpr std::size_t ROTATE_COMMAND_INDEX = 1;
}

void Editor::install_rotate_command(engine::IntrusivePointer<NLCommand>& created) {
    pending_commands[ROTATE_COMMAND_INDEX].reset(created.release_ownership());
}

void Editor::rotate_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action) {
    auto& command_slot = pending_commands[ROTATE_COMMAND_INDEX];
    if (action == 0) {
        if (tool_drag_active) {
            if (command_slot != nullptr) {
                static_cast<ExtendedModifyParkCommand*>(command_slot.get())->stop_modifying();
                commit_reference(command_slot.get());
                command_slot.reset();
                tool_drag_active = false;
                refresh_menu_pending = true;
            } else {
                tool_drag_active = false;
            }
        }
        refresh_panels();
        return;
    }
    hover_view = edit_view;
    if (park != nullptr) {
        auto const orthogonal = edit_view->active_view->orthogonal;
        engine::Vector3<float> origin;
        engine::Vector3<float> direction;
        if (edit_view->pick_ray(static_cast<float>(point->x), static_cast<float>(point->y), origin, direction) && command_slot == nullptr) {
            if (orthogonal) {
                auto const axis = widened(direction);
                auto const pivot = widened(origin);
                std::uint32_t const shortcut_mask = edit_view->shortcut_mask;
                auto created = RotateSelectedPickObjectsCommand::create(park.get(), &axis, &pivot, &shortcut_mask);
                install_rotate_command(created);
            } else {
                auto const mode = PickPositionMode::closest_object;
                auto const pick = pick_editor_position(park.get(), edit_view, &mode, &pick_hint, static_cast<float>(point->x),
                                                       static_cast<float>(point->y), 0.0f);
                if (pick.hit != 0) {
                    engine::Vector3<double> const axis = {.x = 0.0, .y = -1.0, .z = 0.0};
                    auto const pivot = widened(pick.position);
                    std::uint32_t const shortcut_mask = edit_view->shortcut_mask;
                    auto created = RotateSelectedPickObjectsCommand::create(park.get(), &axis, &pivot, &shortcut_mask);
                    install_rotate_command(created);
                }
            }
            if (command_slot != nullptr) {
                static_cast<ExtendedModifyParkCommand*>(command_slot.get())->start_modifying();
                tool_drag_active = true;
                drag_start_point = *point;
                refresh_menu_pending = true;
            }
        }
    }
    refresh_panels();
}

void Editor::rotate_tool_moved(EditView* edit_view, engine::gui::Point const* point, bool pressed) {
    if (!pressed || !tool_drag_active) {
        return;
    }
    auto* command = pending_commands[ROTATE_COMMAND_INDEX].get();
    if (command == nullptr) {
        return;
    }
    auto const delta = point->x - drag_start_point.x;
    double angle = 0.0;
    if (delta != 0) {
        auto const snapping = edit_view->view_mode.snap;
        auto const scaled = static_cast<double>(delta) * 0.05;
        auto const magnitude = std::pow(std::fabs(scaled), 1.8);
        angle = scaled < 0.0 ? -magnitude : magnitude;
        if (snapping != 0) {
            EditorSnap snap;
            snap.initialize(true);
            snap.snap_angle(&angle);
            command = pending_commands[ROTATE_COMMAND_INDEX].get();
        }
    }
    static_cast<ExtendedModifyParkCommand*>(command)->modify_to(angle);
}

namespace {
constexpr std::int32_t MAXIMUM_NAME_LENGTH = 0x14;
}

void Editor::create_scene_object_file(MultiBrowserDialog* dialog, engine::JobState& job, engine::FilePath& chosen) {
    engine::FilePath file_name;
    chosen.get_file_name(file_name.text);
    file_name.remove_extension();
    std::string name = file_name.text;
    auto buttons = engine::gui::StringEditFlag::trims_text | engine::gui::StringEditFlag::requires_file_name | engine::gui::StringEditFlag::requires_input;
    if (!engine::gui::StringEditDialog::show_modal(&buttons, "Create an NL2SCO File?", "Name:", name, MAXIMUM_NAME_LENGTH)) {
        return;
    }
    engine::FilePath target;
    chosen.get_directory(target);
    target.append_component(name.c_str());
    target.append(".nl2sco");
    SceneObjectData scene_object;
    scene_object.model_path.assign(chosen);
    if (engine::File::path_exists(target)) {
        auto const error_button_set = engine::gui::MessageDialogFlag::ok | engine::gui::MessageDialogFlag::error_icon;
        engine::gui::MessageDialog::show_modal("Error", "The NL2SCO File already exists", &error_button_set);
        return;
    }
    if (scene_object.save(job, target)) {
        chosen.assign(target);
        dialog->add_recent_path(chosen);
    }
}

engine::FilePath Editor::choose_scene_object_path(engine::FilePath const& initial_path) {
    if (park == nullptr) {
        return {};
    }
    engine::JobState job;
    std::vector<engine::FilePath> selected_paths;
    MultiBrowserDialog* dialog = nullptr;
    {
        auto const base = park_file_path();
        dialog = open_scene_object_browser("Park Base", base, true, false);
    }
    if (!initial_path.text.empty()) {
        selected_paths.push_back(initial_path);
    }
    dialog->clear_previews();
    if (dialog->run(&selected_paths, false) != engine::gui::DialogResult::accepted) {
        return {};
    }
    if (selected_paths.empty()) {
        return {};
    }
    engine::FilePath relative;
    bool made_relative = false;
    {
        auto const base = park_file_path();
        made_relative = base.make_relative_checked(selected_paths.front(), relative, true);
    }
    if (!made_relative) {
        return {};
    }
    engine::FilePath chosen = selected_paths.front();
    if (chosen.text.c_str()[0] == '/' || chosen.protocol_separator() == -1) {
        std::string extension;
        chosen.get_extension(extension);
        engine::to_lower(extension);
        if (extension != ".nl2sco") {
            create_scene_object_file(dialog, job, chosen);
        }
    }
    return chosen;
}

void Editor::scenery_choose() {
    auto const chosen = choose_scene_object_path(scenery_path);
    if (chosen.text.empty()) {
        return;
    }
    open_scenery_object(&chosen);
}

namespace {
constexpr std::int32_t NO_INSTANCE_INDEX = -1;
}

void Editor::import_instance(Park* imported_park, engine::JobState& job, engine::XMLTagElement* instance_tag,
                               std::shared_ptr<NLSceneObject> const& defined_object, engine::FilePath const& directory) {
    std::shared_ptr<NLSceneObject> const scene_object = defined_object;
    SceneObjectInstanceChange settings;
    instance_tag->get_tag_vector3("pos", settings.translation);
    instance_tag->get_tag_vector3("scale", settings.scale);
    instance_tag->get_tag_vector3("rot", settings.rotation);
    instance_tag->get_tag_text("name", settings.name);
    settings.locked = instance_tag->find_tag_element("lock") != nullptr;
    settings.placement_mode = InstancePlacementMode::scene_object_default;
    if (instance_tag->find_tag_element("lock_on_terrain") != nullptr) {
        settings.placement_mode = InstancePlacementMode::on_terrain;
    }
    settings.dims_tunnel = instance_tag->find_tag_element("dim_tunnel") != nullptr;
    settings.hidden = instance_tag->find_tag_element("hide") != nullptr;
    SceneObjectPlacement placement;
    placement.translation = settings.translation;
    placement.rotation = {};
    placement.scale = {1, 1, 1};
    placement.apply_rotation = false;
    placement.apply_scale = false;
    placement.second_placement_mode = false;
    auto command = AddSceneObjectCommand::create(imported_park, defined_object, &placement);
    execute_command(&job, command.get());
    settings.read_custom_colors(instance_tag);
    settings.read_script_parameters(instance_tag, scene_object.get(), directory);
    settings.read_user_textures(instance_tag, directory);
    auto const instance_index = static_cast<ParkCommandWithIndex*>(command.get())->inserted_element_index();
    if (instance_index != NO_INSTANCE_INDEX) {
        auto change = ChangeSceneryObjectPropertiesCommand::create(imported_park, instance_index, &settings);
        execute_command(&job, change.get());
    }
}

void Editor::import_scenery() {
    ChosenFiles chosen;
    auto* const park = this->park.get();
    ASSERT(park != nullptr);
    engine::gui::FileDialogFlag const flags{};
    auto accepted = false;
    {
        engine::FilePath default_path;
        accepted = choose_existing_files("Import Scenery from XML File", ".xml", "41757812-888b-4772-b33c-f5bfcad2fa03", &default_path, "XML file (*.xml)|*.xml||", &chosen.files, nullptr, &flags);
    }
    if (!accepted) {
        return;
    }
    engine::JobState job;
    engine::XMLDocumentScope document_scope;
    auto& document = document_scope.document;
    auto const* const path = chosen.files.data();
    auto error = document.load_path(*path);
    if (error != nullptr) {
        job.add_load_error(error);
        return;
    }
    auto* const root = document.root.get();
    if (root == nullptr || root->name != "root") {
        job.add_path_error_formatted(*path, "no <root> tag found");
        return;
    }
    auto* const scenery = root->find_tag_element("scenery");
    if (scenery == nullptr) {
        job.add_path_error_formatted(*path, "no <scenery> tag found");
        return;
    }
    WaitCursorScope const wait_cursor(engine::gui::is_initialized());
    engine::FilePath directory = *path;
    directory.reduce_to_directory();
    begin_command_group(&job);
    std::string object_identifier;
    std::string object_path_text;
    std::map<std::string, std::shared_ptr<NLSceneObject>> objects;
    auto children = scenery->tag_elements();
    while (auto* const tag = children.next()) {
        if (tag->name == "instance") {
            if (!tag->get_attribute("object", object_identifier)) {
                continue;
            }
            if (object_identifier.empty()) {
                continue;
            }
            auto const found = objects.find(object_identifier);
            if (found == objects.end()) {
                continue;
            }
            import_instance(park, job, tag, found->second, directory);
        } else if (tag->name == "object") {
            if (!tag->get_attribute("id", object_identifier)) {
                continue;
            }
            if (!tag->get_attribute("path", object_path_text)) {
                continue;
            }
            if (object_identifier.empty() || object_path_text.empty()) {
                continue;
            }
            if (objects.find(object_identifier) != objects.end()) {
                continue;
            }
            engine::FilePath object_file;
            object_file.text = object_path_text;
            if (!object_file.is_local_path(true)) {
                continue;
            }
            directory.resolve_relative(object_file, object_file);
            std::int32_t status = 0;
            auto scene_object = park->load_scene_object(job, object_file, 0, nullptr, &status);
            if (scene_object != nullptr) {
                objects.try_emplace(object_identifier, scene_object);
            }
        }
    }
    end_command_group(&job, "Import Scenery");
}

namespace {
constexpr std::size_t SCENERY_OBJECT_PANEL_INDEX = 0;

constexpr std::int32_t USER_TEXTURE_SLOT_COUNT = 16;

constexpr std::size_t USER_COLOR_COUNT = 16;

constexpr std::array<std::int32_t, 2> COLOR_LABEL_COLUMNS = {0x39, 0xde};

constexpr std::array<std::int32_t, 2> COLOR_FIELD_COLUMNS = {0x14, 0xb8};

struct ScriptLayout {
    std::int32_t row_height;
    std::int32_t panel_width;
    std::int32_t margin;
    std::int32_t label_top;
    std::int32_t field_top;
    std::int32_t label_width;
    std::int32_t text_width;
    std::int32_t combo_width;
    std::int32_t button_left;
    std::int32_t button_width;
    std::int32_t integer_width;
    std::int32_t check_box_height;
    std::int32_t check_box_top;
    std::int32_t enum_width;
    std::int32_t line_height;
    std::int32_t line_margin;
};

void set_position(engine::gui::View& view, std::int32_t x, std::int32_t y) {
    set_rect(view, {.x = x, .y = y, .width = view.rect.width, .height = view.rect.height});
}

void set_width(engine::gui::View& view, std::int32_t width) {
    set_rect(view, {.x = view.rect.x, .y = view.rect.y, .width = width, .height = view.rect.height});
}

void set_default_height(engine::gui::View& view) {
    set_rect(view, {.x = view.rect.x, .y = view.rect.y, .width = view.rect.width, .height = view.default_size.height});
}

void set_indexed_identifier(engine::gui::View& view, char const* format, std::int32_t index) {
    std::array<char, 0x100> identifier;
    std::snprintf(identifier.data(), identifier.size(), format, index);
    view.set_identifier(identifier.data());
}

struct ScriptRow {
    engine::gui::Window* panel;
    Editor* editor;
    engine::gui::View* container;
    ScriptParameter const* parameter;
    ScriptParameterValue* value;
    ScriptLayout const* layout;
    std::int32_t index;
    std::string* text;
    engine::FilePath* base_path;

    std::int32_t build_check_box();
    std::int32_t build_enumeration();
    std::int32_t build_number();
    std::int32_t build_text();
    std::int32_t build_path();
    std::int32_t build_coaster_reference();
    std::int32_t build_trigger_reference();
    std::int32_t build_block_reference();
    std::int32_t build_special_track_reference();
    std::int32_t build_separator();

private:
    engine::RefObject* event_callback() const;
    engine::IntrusivePointer<engine::gui::LabelView> add_label();
    void configure_field(engine::gui::View& view, std::int32_t width);
    void finish_combo_box(engine::gui::ComboBoxView& combo, std::int32_t selected);
    engine::IntrusivePointer<engine::gui::ComboBoxView> create_reference_combo_box();
};

engine::RefObject* ScriptRow::event_callback() const {
    return static_cast<engine::gui::GUIObject const*>(panel)->event_callback.get();
}

engine::IntrusivePointer<engine::gui::LabelView> ScriptRow::add_label() {
    auto label = engine::gui::create_label_view();
    label->set_text(parameter->label.c_str());
    set_position((*label.get()), layout->margin, layout->label_top);
    set_width((*label.get()), layout->label_width);
    container->add_child(label.get());
    return label;
}

void ScriptRow::configure_field(engine::gui::View& view, std::int32_t width) {
    set_position(view, layout->margin, layout->field_top);
    set_width(view, width);
    set_default_height(view);
    view.set_tooltip(parameter->description);
}

void add_entity_item(engine::gui::ComboBoxView& combo, std::string const& value, std::string& full, std::string const& coaster_name,
                     std::string const& entity_name, std::int32_t& selected) {
    assign_entity_path(full, coaster_name, entity_name);
    if (full == value) {
        selected = static_cast<std::int32_t>(combo.list->items.size());
    }
    combo.add_item(full.c_str(), true);
}

void ScriptRow::finish_combo_box(engine::gui::ComboBoxView& combo, std::int32_t selected) {
    combo.select_item(selected, false);
    combo.refresh_items();
    set_indexed_identifier(combo, "scriptparam%d.combobox", index);
    container->add_child(&combo);
}

engine::IntrusivePointer<engine::gui::ComboBoxView> ScriptRow::create_reference_combo_box() {
    auto combo = engine::gui::create_combo_box_view();
    set_position((*combo.get()), layout->margin, layout->field_top);
    set_width((*combo.get()), layout->combo_width);
    set_default_height((*combo.get()));
    combo->set_tooltip(parameter->description);
    combo->set_event_callback_object(event_callback());
    combo->add_item("<None>", true);
    return combo;
}

std::int32_t ScriptRow::build_check_box() {
    auto check_box = engine::gui::create_check_box_view();
    set_position((*check_box.get()), layout->margin, layout->check_box_top);
    check_box->set_tooltip(parameter->description);
    check_box->set_event_callback_object(event_callback());
    check_box->set_boolean_value(value->bool_value);
    check_box->set_text(parameter->label.c_str());
    set_indexed_identifier((*check_box.get()), "scriptparam%d.checkbox", index);
    container->add_child(check_box.get());
    return layout->check_box_height;
}

std::int32_t ScriptRow::build_enumeration() {
    auto label = add_label();
    std::vector<std::string> items;
    if (!parameter->enums.empty()) {
        engine::split_escaped(',', 0, parameter->enums.c_str(), items);
    }
    if (items.empty()) {
        std::uint32_t const flags = static_cast<std::uint32_t>(engine::gui::TextFieldFlag::right_aligned);
        auto field = engine::gui::create_text_field_view(flags, engine::gui::TextFieldValueType::integer);
        configure_field((*field.get()), layout->integer_width);
        field->set_integer_value(value->integer_value);
        field->set_event_callback_object(event_callback());
        set_indexed_identifier((*field.get()), "scriptparam%d.textfield", index);
        container->add_child(field.get());
    } else {
        auto combo = engine::gui::create_combo_box_view();
        for (auto const& item : items) {
            combo->add_item(item.c_str(), false);
        }
        combo->refresh_items();
        configure_field((*combo.get()), layout->enum_width);
        combo->set_integer_value(value->integer_value);
        combo->set_event_callback_object(event_callback());
        set_indexed_identifier((*combo.get()), "scriptparam%denum.combobox", index);
        container->add_child(combo.get());
    }
    return layout->row_height;
}

std::int32_t ScriptRow::build_number() {
    auto label = add_label();
    std::uint32_t const flags = static_cast<std::uint32_t>(engine::gui::TextFieldFlag::right_aligned);
    auto field = engine::gui::create_text_field_view(flags, engine::gui::TextFieldValueType::number);
    configure_field((*field.get()), layout->integer_width);
    field->set_numeric_value(value->double_value);
    field->set_event_callback_object(event_callback());
    set_indexed_identifier((*field.get()), "scriptparam%d.textfield", index);
    container->add_child(field.get());
    return layout->row_height;
}

std::int32_t ScriptRow::build_text() {
    auto label = add_label();
    std::uint32_t const flags = 0;
    auto field = engine::gui::create_text_field_view(flags, engine::gui::TextFieldValueType::plain);
    configure_field((*field.get()), layout->text_width);
    field->set_event_callback_object(event_callback());
    field->set_string_value_checked(value->string_value.c_str());
    set_indexed_identifier((*field.get()), "scriptparam%d.textfield", index);
    container->add_child(field.get());
    return layout->row_height;
}

std::int32_t ScriptRow::build_path() {
    auto label = add_label();
    std::uint32_t const flags = 0;
    auto field = engine::gui::create_text_field_view(flags, engine::gui::TextFieldValueType::plain);
    configure_field((*field.get()), layout->text_width);
    field->set_event_callback_object(event_callback());
    {
        auto const park_path = park_file_path();
        park_path.relative_path_via_original(value->path_value, *base_path);
    }
    base_path->get_text(*text);
    field->set_string_value_checked(text->c_str());
    set_indexed_identifier((*field.get()), "scriptparam%d.textfield", index);
    container->add_child(field.get());
    auto button = engine::gui::create_button_view_with_text("...");
    set_position((*button.get()), layout->button_left, layout->field_top);
    set_width((*button.get()), layout->button_width);
    set_default_height((*button.get()));
    button->set_event_callback_object(event_callback());
    set_indexed_identifier((*button.get()), "scriptparam%d.button", index);
    container->add_child(button.get());
    return layout->row_height;
}

std::int32_t ScriptRow::build_coaster_reference() {
    auto label = add_label();
    auto combo = create_reference_combo_box();
    std::int32_t selected = 0;
    if (auto* const park = editor->park.get(); park != nullptr) {
        for (auto const& coaster : park->coasters) {
            auto const& name = coaster->name();
            if (name.empty()) {
                continue;
            }
            if (name == value->string_value) {
                selected = static_cast<std::int32_t>(combo->list->items.size());
            }
            combo->add_item(name.c_str(), true);
        }
    }
    finish_combo_box(*combo.get(), selected);
    return layout->row_height;
}

std::int32_t ScriptRow::build_trigger_reference() {
    auto label = add_label();
    auto combo = create_reference_combo_box();
    std::int32_t selected = 0;
    if (auto* const park = editor->park.get(); park != nullptr) {
        std::string full;
        for (auto const& coaster : park->coasters) {
            if (coaster->name().empty()) {
                continue;
            }
            auto const track_count = static_cast<std::int32_t>(coaster->custom_tracks.size());
            if (track_count < 1) {
                continue;
            }
            for (std::uint64_t track_index = 0; track_index != static_cast<std::uint32_t>(track_count); ++track_index) {
                ASSERT_VECTOR_INDEX(track_index, coaster->custom_tracks.size());
                auto* const track = coaster->custom_tracks[track_index].get();
                for (auto const& point : track->track_points) {
                    auto* const trigger_point = point->as_track_trigger_point();
                    if (trigger_point == nullptr) {
                        continue;
                    }
                    auto* const trigger = trigger_point->trigger.get();
                    if (trigger->name().empty()) {
                        continue;
                    }
                    add_entity_item(*combo.get(), value->string_value, full, coaster->name(), trigger->name(), selected);
                }
            }
        }
    }
    finish_combo_box(*combo.get(), selected);
    return layout->row_height;
}

std::int32_t ScriptRow::build_block_reference() {
    auto label = add_label();
    auto combo = create_reference_combo_box();
    std::int32_t selected = 0;
    if (auto* const park = editor->park.get(); park != nullptr) {
        std::string full;
        for (auto const& coaster : park->coasters) {
            if (coaster->name().empty()) {
                continue;
            }
            auto const node_count = static_cast<std::int32_t>(coaster->block_nodes.size());
            if (node_count < 1) {
                continue;
            }
            for (std::uint64_t node_index = 0; node_index != static_cast<std::uint32_t>(node_count); ++node_index) {
                ASSERT_VECTOR_INDEX(node_index, coaster->block_nodes.size());
                auto* const node = coaster->block_nodes[node_index];
                if (node->block_name()->empty()) {
                    continue;
                }
                add_entity_item(*combo.get(), value->string_value, full, coaster->name(), *node->block_name(), selected);
            }
        }
    }
    finish_combo_box(*combo.get(), selected);
    return layout->row_height;
}

std::int32_t ScriptRow::build_special_track_reference() {
    auto label = add_label();
    auto combo = create_reference_combo_box();
    std::int32_t selected = 0;
    if (auto* const park = editor->park.get(); park != nullptr) {
        std::string full;
        for (auto const& coaster : park->coasters) {
            if (coaster->name().empty()) {
                continue;
            }
            auto const track_count = static_cast<std::int32_t>(coaster->special_tracks.size());
            if (track_count < 1) {
                continue;
            }
            for (std::uint64_t track_index = 0; track_index != static_cast<std::uint32_t>(track_count); ++track_index) {
                ASSERT_VECTOR_INDEX(track_index, coaster->special_tracks.size());
                auto* const track = coaster->special_tracks[track_index].get();
                if (track->name().empty()) {
                    continue;
                }
                add_entity_item(*combo.get(), value->string_value, full, coaster->name(), track->name(), selected);
            }
        }
    }
    finish_combo_box(*combo.get(), selected);
    return layout->row_height;
}

std::int32_t ScriptRow::build_separator() {
    auto line = engine::gui::create_horizontal_line_view();
    engine::gui::Attachment attachment{.left = true,
                                     .right = true,
                                     .top = true,
                                     .bottom = true,
                                     .left_margin = layout->line_margin,
                                     .right_margin = layout->line_margin,
                                     .top_margin = layout->label_top};
    line->set_attachment(attachment);
    container->add_child(line.get());
    return layout->line_height;
}

void copy_script_value(ScriptParameterValue* target, ScriptParameterValue const* source) {
    target->double_value = source->double_value;
    target->path_value.assign(source->path_value);
    target->string_value = source->string_value;
    target->integer_value = source->integer_value;
    target->bool_value = source->bool_value;
    target->identifiers = source->identifiers;
}
}

void Editor::show_empty_selection(engine::gui::Window* panel, engine::gui::View* base_view) {
    panel->set_view_string("objectpath.textfield", "");
    panel->set_view_numeric("posx.textfield", 0.0);
    panel->set_view_numeric("posy.textfield", 0.0);
    panel->set_view_numeric("posz.textfield", 0.0);
    panel->set_view_numeric("scalex.textfield", 1.0);
    panel->set_view_numeric("scaley.textfield", 1.0);
    panel->set_view_numeric("scalez.textfield", 1.0);
    panel->set_view_numeric("rotx.textfield", 0.0);
    panel->set_view_numeric("roty.textfield", 0.0);
    panel->set_view_numeric("rotz.textfield", 0.0);
    panel->set_view_string("entityname.textfield", "");
    panel->set_view_enabled("entityname.textfield", false);
    panel->set_view_enabled("objectpath.textfield", false);
    panel->set_view_enabled("browsescopath.button", false);
    panel->set_view_boolean("dimtunnel.checkbox", false);
    panel->set_view_boolean("lockinstance.checkbox", false);
    panel->set_view_boolean("hide.checkbox", false);
    panel->set_view_boolean("lockonterrain.checkbox", false);
    panel->set_view_boolean("uniformscale.checkbox", true);
    reset_scenery_object_views(panel, base_view, 0);
}

void Editor::reset_scenery_object_views(engine::gui::Window* window, engine::gui::View* base_view, std::int32_t color_row_count) {
    auto const scale = engine::gui::scale();
    std::array<char, 0x100> identifier;
    std::snprintf(identifier.data(), identifier.size(), "scriptparam%d.view", 0);
    auto view = window->find_view(identifier.data());
    if (view.get() != nullptr) {
        std::int32_t index = 1;
        while (true) {
            view->parent_view->remove_child_view(view.get());
            view.reset();
            std::snprintf(identifier.data(), identifier.size(), "scriptparam%d.view", index);
            view = window->find_view(identifier.data());
            ++index;
            if (view.get() == nullptr) {
                break;
            }
        }
    }
    for (std::int32_t index = 0; index != USER_TEXTURE_SLOT_COUNT; ++index) {
        std::snprintf(identifier.data(), identifier.size(), "usertex%d.view", index);
        auto texture_view = window->find_view(identifier.data());
        if (texture_view.get() != nullptr) {
            texture_view->parent_view->remove_child_view(texture_view.get());
        }
    }
    auto const rows = (color_row_count + 1) / 2 * 35 + 295;
    base_view->set_preferred_size(base_view->preferred_size.width, static_cast<std::int32_t>(scale * static_cast<float>(rows)));
}

void Editor::update_scenery_object_panel() {
    FlagGuard guard(filling_instance_panel);
    auto* const panel = panel_windows[SCENERY_OBJECT_PANEL_INDEX].get();
    if (panel == nullptr) {
        return;
    }
    auto base_view = panel->find_view("base.view");
    if (base_view.get() == nullptr) {
        return;
    }
    std::string text;
    engine::FilePath base_path;
    engine::gui::Point scroll_position{};
    auto scroll_view = panel->find_scroll_view("scroll");
    if (scroll_view.get() != nullptr) {
        scroll_position = scroll_view->scroll_position;
    }
    panel->set_view_text("posxunit.label", current_length_unit_name());
    panel->set_view_text("posyunit.label", current_length_unit_name());
    panel->set_view_text("poszunit.label", current_length_unit_name());
    for (std::int32_t index = 0; index != static_cast<std::int32_t>(USER_COLOR_COUNT); ++index) {
        std::array<char, 0x100> identifier;
        std::snprintf(identifier.data(), identifier.size(), "customcolor%d.color", index);
        panel->set_view_visible(identifier.data(), false);
        std::snprintf(identifier.data(), identifier.size(), "customcolor%d.label", index);
        panel->set_view_visible(identifier.data(), false);
    }
    auto* const park = this->park.get();
    auto* const instance = park == nullptr ? nullptr : park->single_selected_scene_object_instance(nullptr);
    if (instance == nullptr) {
        show_empty_selection(panel, base_view.get());
    } else {
        auto* const scene_object = instance->scene_object.get();
        auto const scale = engine::gui::scale();
        std::int32_t row = 0;
        for (std::int32_t entry = 0; entry != static_cast<std::int32_t>(USER_COLOR_COUNT); ++entry) {
            auto const* const found = scene_object->data.user_color(entry);
            if (found == nullptr) {
                continue;
            }
            auto const& user_color = *found;
            auto const column = static_cast<std::size_t>(row % 2);
            auto const row_top = row / 2 * 35;
            std::array<char, 0x100> identifier;
            std::snprintf(identifier.data(), identifier.size(), "customcolor%d.label", entry);
            auto label = panel->find_label_view(identifier.data());
            if (label.get() == nullptr) {
                label = engine::gui::create_label_view();
                label->set_identifier(identifier.data());
                base_view->add_child(label.get());
            }
            label->set_visible(true);
            set_position((*label.get()), engine::scaled_rounded(COLOR_LABEL_COLUMNS[column], scale), engine::scaled_rounded(row_top + 302, scale));
            if (user_color.label.empty()) {
                text.assign("Color ");
                text.append(std::to_string(entry + 1));
            } else {
                text = user_color.label;
            }
            label->set_text(text.c_str());
            std::uint32_t color;
            if (instance->user_color_enabled(static_cast<std::uint32_t>(entry))) {
                color = instance->user_color(static_cast<std::uint32_t>(entry));
            } else {
                color = user_color.default_color.channels;
            }
            std::snprintf(identifier.data(), identifier.size(), "customcolor%d.color", entry);
            auto field = panel->find_color_field_view(identifier.data());
            if (field.get() == nullptr) {
                field = engine::gui::create_color_field_view();
                field->set_identifier(identifier.data());
                {
                    auto callback = static_cast<engine::gui::GUIObject const*>(panel)->event_callback_reference();
                    field->set_event_callback(callback);
                }
                field->set_tooltip("This color can control material properties of the scene object");
                set_rect((*field.get()), {.x = field->rect.x, .y = field->rect.y, .width = 30, .height = 30});
                base_view->add_child(field.get());
            }
            field->set_visible(true);
            set_position((*field.get()), engine::scaled_rounded(COLOR_FIELD_COLUMNS[column], scale), engine::scaled_rounded(row_top + 294, scale));
            field->set_foreground_color(color);
            ++row;
        }
        scene_object->path.get_text(text);
        panel->set_view_string("objectpath.textfield", text.c_str());
        panel->set_view_enabled("objectpath.textfield", true);
        panel->set_view_numeric("posx.textfield", current_length_to_unit(static_cast<double>(instance->translation.x)));
        panel->set_view_numeric("posy.textfield", current_length_to_unit(static_cast<double>(instance->translation.y)));
        panel->set_view_numeric("posz.textfield", current_length_to_unit(static_cast<double>(instance->translation.z)));
        panel->set_view_numeric("scalex.textfield", static_cast<double>(instance->scale.x));
        panel->set_view_numeric("scaley.textfield", static_cast<double>(instance->scale.y));
        panel->set_view_numeric("scalez.textfield", static_cast<double>(instance->scale.z));
        panel->set_view_boolean("uniformscale.checkbox", has_flag(instance->flags, SceneObjectInstanceFlag::keep_uniform_scale) ||
                                                             (scene_object->data.flags & scene_object_flags::FORCE_UNIFORM_SCALE) != 0);
        panel->set_view_numeric("rotx.textfield", static_cast<double>(instance->rotation.x) * RADIANS_TO_DEGREES);
        panel->set_view_numeric("roty.textfield", static_cast<double>(instance->rotation.y) * RADIANS_TO_DEGREES);
        panel->set_view_numeric("rotz.textfield", static_cast<double>(instance->rotation.z) * RADIANS_TO_DEGREES);
        if ((scene_object->data.flags & (1u << 1)) == 0) {
            panel->set_view_string("entityname.textfield", instance_name(instance).c_str());
            panel->set_view_enabled("entityname.textfield", true);
        } else {
            panel->set_view_string("entityname.textfield", "world");
            panel->set_view_enabled("entityname.textfield", false);
            panel->set_view_tooltip("entityname.textfield", "");
        }
        panel->set_view_boolean("dimtunnel.checkbox", has_flag(instance->flags, SceneObjectInstanceFlag::dims_in_tunnel));
        panel->set_view_boolean("lockinstance.checkbox", has_flag(instance->flags, SceneObjectInstanceFlag::locked));
        panel->set_view_boolean("hide.checkbox", has_flag(instance->flags, SceneObjectInstanceFlag::hidden));
        panel->set_view_boolean("lockonterrain.checkbox", instance->is_placed());
        reset_scenery_object_views(panel, base_view.get(), row);
        auto const pixels = [scale](float value) { return static_cast<std::int32_t>(scale * value); };
        auto const margin = pixels(20.0f);
        auto const text_width = pixels(285.0f);
        auto const gap = pixels(5.0f);
        ScriptLayout const layout{
            .row_height = pixels(50.0f),
            .panel_width = pixels(350.0f),
            .margin = margin,
            .label_top = static_cast<std::int32_t>(scale + scale),
            .field_top = pixels(18.0f),
            .label_width = pixels(110.0f),
            .text_width = text_width,
            .combo_width = pixels(325.0f),
            .button_left = margin + text_width + gap,
            .button_width = pixels(35.0f),
            .integer_width = pixels(90.0f),
            .check_box_height = pixels(34.0f),
            .check_box_top = pixels(6.0f),
            .enum_width = pixels(180.0f),
            .line_height = static_cast<std::int32_t>(scale * 16.0f),
            .line_margin = pixels(10.0f),
        };
        auto y = engine::scaled_rounded((row + 1) / 2 * 35 + 295, scale);
        auto& parameters = scene_object->data.scripts.parameters;
        if (!parameters.empty()) {
            y = static_cast<std::int32_t>(scale * 10.0f + static_cast<float>(y));
            std::int32_t parameter_index = 0;
            for (auto* parameter = parameters.data(); parameter != parameters.data() + parameters.size(); ++parameter) {
                ScriptValueStorage defaults(parameter);
                ScriptValueStorage current;
                auto const* const found = instance->script_parameter_value(parameter->id);
                if (found != nullptr && script_parameter_values_differ(found, defaults.get())) {
                    copy_script_value(current.get(), found);
                } else {
                    copy_script_value(current.get(), defaults.get());
                }
                auto container = engine::gui::create_plain_view();
                set_indexed_identifier(*container.get(), "scriptparam%d.view", parameter_index);
                base_view->add_child(container.get());
                ScriptRow script_row{
                    .panel = panel,
                    .editor = this,
                    .container = container.get(),
                    .parameter = parameter,
                    .value = current.get(),
                    .layout = &layout,
                    .index = parameter_index,
                    .text = &text,
                    .base_path = &base_path,
                };
                std::int32_t advance = 0;
                auto const container_height = [&](std::int32_t height) {
                    set_rect(*container.get(), {.x = 0, .y = y, .width = layout.panel_width, .height = height});
                };
                switch (parameter->type) {
                case ScriptParameterType::bool_value:
                    container_height(layout.check_box_height);
                    advance = script_row.build_check_box();
                    break;
                case ScriptParameterType::int_value:
                    container_height(layout.row_height);
                    advance = script_row.build_enumeration();
                    break;
                case ScriptParameterType::double_value:
                    container_height(layout.row_height);
                    advance = script_row.build_number();
                    break;
                case ScriptParameterType::string_value:
                    container_height(layout.row_height);
                    advance = script_row.build_text();
                    break;
                case ScriptParameterType::coaster:
                    container_height(layout.row_height);
                    advance = script_row.build_coaster_reference();
                    break;
                case ScriptParameterType::trigger:
                    container_height(layout.row_height);
                    advance = script_row.build_trigger_reference();
                    break;
                case ScriptParameterType::block_section:
                    container_height(layout.row_height);
                    advance = script_row.build_block_reference();
                    break;
                case ScriptParameterType::special_track:
                    container_height(layout.row_height);
                    advance = script_row.build_special_track_reference();
                    break;
                case ScriptParameterType::resource_any:
                case ScriptParameterType::resource_text:
                case ScriptParameterType::resource_audio:
                case ScriptParameterType::resource_video:
                    container_height(layout.row_height);
                    advance = script_row.build_path();
                    break;
                case ScriptParameterType::separator:
                    container_height(layout.line_height);
                    advance = script_row.build_separator();
                    break;
                default:
                    break;
                }
                y += advance;
                ++parameter_index;
            }
        }
        std::int32_t texture_index = 0;
        for (auto const& slot : scene_object->data.user_texture_slots) {
            engine::FilePath path;
            if (auto const* const instance_path = instance->user_texture_path(static_cast<std::uint32_t>(texture_index)); instance_path != nullptr) {
                path.assign(*instance_path);
            }
            auto container = engine::gui::create_plain_view();
            set_indexed_identifier(*container.get(), "usertex%d.view", texture_index);
            base_view->add_child(container.get());
            y = static_cast<std::int32_t>(static_cast<float>(y) + scale * 10.0f);
            set_rect(*container.get(), {.x = 0, .y = y, .width = layout.panel_width, .height = layout.row_height});
            auto label = engine::gui::create_label_view();
            label->set_text(slot.label.c_str());
            set_position((*label.get()), layout.margin, layout.label_top);
            set_width((*label.get()), layout.label_width);
            container->add_child(label.get());
            std::uint32_t const flags = 0;
            auto field = engine::gui::create_text_field_view(flags, engine::gui::TextFieldValueType::plain);
            set_position((*field.get()), layout.margin, layout.field_top);
            set_width((*field.get()), layout.text_width);
            set_default_height((*field.get()));
            field->set_tooltip(slot.description);
            field->set_event_callback_object(static_cast<engine::gui::GUIObject const*>(panel)->event_callback.get());
            {
                auto const park_path = park_file_path();
                park_path.relative_path_via_original(path, base_path);
            }
            base_path.get_text(text);
            field->set_string_value_checked(text.c_str());
            set_indexed_identifier((*field.get()), "usertex%d.textfield", texture_index);
            container->add_child(field.get());
            auto button = engine::gui::create_button_view_with_text("...");
            set_position((*button.get()), layout.button_left, layout.field_top);
            set_width((*button.get()), layout.button_width);
            set_default_height((*button.get()));
            button->set_event_callback_object(static_cast<engine::gui::GUIObject const*>(panel)->event_callback.get());
            set_indexed_identifier((*button.get()), "usertex%d.button", texture_index);
            container->add_child(button.get());
            ++texture_index;
            y += layout.row_height;
        }
        base_view->set_preferred_size(layout.panel_width, static_cast<std::int32_t>(scale * 10.0f + static_cast<float>(y)));
        if (scroll_view.get() != nullptr) {
            scroll_view->scroll_to(&scroll_position);
        }
    }
}

namespace {
using InstanceFilter = std::function<bool(SceneObjectInstance*)>;

using CreateInstanceCommand = engine::IntrusivePointer<NLCommand> (*)(Park*, std::int32_t, bool);
}

engine::IntrusivePointer<engine::gui::TreeView> Editor::overview_tree() {
    return panel_windows[OVERVIEW_PANEL_INDEX]->find_tree_view("scenery.tree");
}

void Editor::apply_to_instances(SceneObjectInstanceReferences const& instances, engine::IntrusivePointer<NLCommand> (*create)(Park*, std::int32_t, bool), bool value, char const* name) {
    if (instances.references.empty()) {
        return;
    }
    engine::JobState job;
    begin_command_group(&job);
    for (auto const& instance : instances.references) {
        auto const index = park->scene_object_instance_index(instance.get());
        auto command = create(park.get(), index, value);
        execute_command(&job, command.get());
    }
    end_command_group(&job, name);
    refresh_view_pending = true;
    refresh_views_and_menu();
    refresh_panels();
}

void Editor::change_selected_instances(std::function<bool(SceneObjectInstance*)> const& filter, engine::IntrusivePointer<NLCommand> (*create)(Park*, std::int32_t, bool), bool value, char const* name) {
    auto const instances = iterate_all_selected_instances_from_scenery_overview_tree(filter);
    apply_to_instances(instances, create, value, name);
}

namespace {
void change_all_instances(Editor* editor, InstanceFilter const& filter, CreateInstanceCommand create, bool value, char const* name) {
    auto const instances = editor->collect_scenery_instances(filter);
    editor->apply_to_instances(instances, create, value, name);
}
}

void Editor::show_edit_message(char const* text) {
    auto const buttons = engine::gui::MessageDialogFlag::ok | engine::gui::MessageDialogFlag::info_icon;
    engine::gui::MessageDialog::show_modal("Edit", text, &buttons);
}

void Editor::delete_selected_items() {
    auto tree = overview_tree();
    if (tree.get() == nullptr) {
        return;
    }
    reset_selection();
    auto* const current_park = park.get();
    if (current_park != nullptr) {
        std::function<bool(engine::gui::TreeItem*, std::int32_t)> const selector = [current_park](engine::gui::TreeItem* item, std::int32_t) {
            if (item->selected != 0) {
                select_scenery_tree_item(current_park, item, true);
            }
            return true;
        };
        tree->iterate_with_index(selector);
    }
    delete_selection();
}

bool Editor::handle_overview_button(engine::gui::GUIObject* source) {
    if (source->has_identifier("lock.button")) {
        change_selected_instances(
            [](SceneObjectInstance* instance) { return !has_flag(instance->flags, SceneObjectInstanceFlag::locked); }, &create_change_lock_command, true,
            "Lock Scenery");
        return true;
    }
    if (source->has_identifier("unlock.button")) {
        change_selected_instances(
            [](SceneObjectInstance* instance) { return has_flag(instance->flags, SceneObjectInstanceFlag::locked); }, &create_change_lock_command, false,
            "Lock Scenery");
        return true;
    }
    if (source->has_identifier("hide.button")) {
        change_selected_instances(
            [](SceneObjectInstance* instance) { return !has_flag(instance->flags, SceneObjectInstanceFlag::hidden); }, &create_change_hide_command, true,
            "Hide Scenery");
        return true;
    }
    if (source->has_identifier("unhide.button")) {
        change_selected_instances(
            [](SceneObjectInstance* instance) { return has_flag(instance->flags, SceneObjectInstanceFlag::hidden); }, &create_change_hide_command, false,
            "Unhide Scenery");
        return true;
    }
    if (source->has_identifier("unhideall.button")) {
        change_all_instances(
            this, [](SceneObjectInstance* instance) { return has_flag(instance->flags, SceneObjectInstanceFlag::hidden); }, &create_change_hide_command, false,
            "Unhide Scenery");
        return true;
    }
    if (source->has_identifier("delete.button")) {
        delete_selected_items();
        return true;
    }
    if (source->has_identifier("deleteinvalid.button")) {
        delete_invalid_scenery_references();
        return true;
    }
    if (source->has_identifier("properties.button")) {
        show_properties_of_selected_item();
        return true;
    }
    if (source->has_identifier("replace.button")) {
        replace_selected_scene_objects();
        return true;
    }
    if (source->has_identifier("reload.button")) {
        reload_selected_item();
        return true;
    }
    if (source->has_identifier("edit.button")) {
        edit_selected_scene_object();
        return true;
    }
    if (source->has_identifier("choose.button")) {
        choose_selected_scene_object();
        return true;
    }
    return false;
}

namespace {
bool handle_item_toggled(Editor* editor, engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (!source->has_identifier("scenery.tree")) {
        return false;
    }
    auto const index = data->argument;
    if (index == -1) {
        return true;
    }
    ASSERT(std::holds_alternative<bool>(data->first) && std::holds_alternative<bool>(data->second));
    editor->update_selection_from_object_overview(index, std::get<bool>(data->first), std::get<bool>(data->second));
    return true;
}
}

SceneObjectInstanceReferences Editor::collect_scenery_instances(std::function<bool(SceneObjectInstance*)> const& filter) {
    SceneObjectInstanceReferences result;
    auto* const park = this->park.get();
    if (park == nullptr) {
        return result;
    }
    for (auto const& instance : park->scene_object_instances) {
        if (instance == nullptr) {
            continue;
        }
        if (filter(instance.get())) {
            result.references.push_back(instance);
        }
    }
    return result;
}

void Editor::update_selection_from_object_overview(std::int32_t index, bool toggle, bool extend) {
    if (park != nullptr && panel_windows[OVERVIEW_PANEL_INDEX] != nullptr && panel_windows[OVERVIEW_PANEL_INDEX]->shown) {
        auto tree = overview_tree();
        if (tree.get() != nullptr) {
            if (!toggle && !extend) {
                reset_selection();
                auto item = tree->item_at_index(index);
                if (item.get() != nullptr) {
                    select_scenery_tree_item(park.get(), item.get(), true);
                }
            } else if (toggle) {
                auto item = tree->item_at_index(index);
                if (item.get() != nullptr) {
                    select_scenery_tree_item(park.get(), item.get(), item->selected == 0);
                }
            } else {
                auto item = tree->item_at_index(index);
                if (item.get() != nullptr && item->selected == 0) {
                    std::int32_t before = -1;
                    std::int32_t after = -1;
                    std::function<bool(engine::gui::TreeItem*, std::int32_t)> const find_neighbors = [&](engine::gui::TreeItem* candidate, std::int32_t row) {
                        if (index > row) {
                            if (candidate->has_rect != 0 && candidate->selected != 0) {
                                before = row;
                            }
                        } else if (index < row) {
                            if (after == -1 && candidate->has_rect != 0 && candidate->selected != 0) {
                                after = row;
                            }
                        }
                        return true;
                    };
                    tree->iterate_with_index(find_neighbors);
                    if (before != -1) {
                        auto* const park = this->park.get();
                        std::function<bool(engine::gui::TreeItem*, std::int32_t)> const select_range = [index, before, park](engine::gui::TreeItem* candidate,
                                                                                                                           std::int32_t row) {
                            if (before < row && index >= row) {
                                select_scenery_tree_item(park, candidate, true);
                            }
                            return index >= row;
                        };
                        tree->iterate_with_index(select_range);
                    } else if (after != -1) {
                        auto* const park = this->park.get();
                        std::function<bool(engine::gui::TreeItem*, std::int32_t)> const select_range = [index, after, park](engine::gui::TreeItem* candidate,
                                                                                                                          std::int32_t row) {
                            if (index <= row && after > row) {
                                select_scenery_tree_item(park, candidate, true);
                            }
                            return after > row;
                        };
                        tree->iterate_with_index(select_range);
                    }
                }
            }
        }
    }
    update_object_overview_window_buttons();
    refresh_view_pending = true;
    refresh_views_and_menu();
    refresh_panels();
}

void Editor::refresh_views_and_menu() {
    obtain_views()->refresh_views();
    refresh_menu_pending = true;
    redraw_pending = 1;
}

void Editor::reload_scenery_with_messages(NLSceneObject* scene_object, bool restore_selection) {
    engine::JobState job;
    auto const was_modified = is_park_modified();
    auto result = false;
    if (scene_object != nullptr && park != nullptr) {
        WaitCursorScope const wait_cursor(engine::gui::is_initialized());
        result = reload_scene_object_instances(&job, scene_object, restore_selection);
        park->update_changes(nullptr);
    }
    engine::show_job_messages(&job, job_message_level);
    auto const modified = is_park_modified();
    if (!modified || was_modified || result) {
        return;
    }
    if (!is_park_modified()) {
        return;
    }
    clear_park_modified();
    refresh_menu_pending = true;
    refresh_panels();
}

bool Editor::handle_overview_panel_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    auto* const editor = this;
    if (input_blocked()) {
        return false;
    }
    if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::pressed)) {
        return handle_overview_button(source);
    }
    if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::tree_selection_changed)) {
        return handle_item_toggled(editor, source, data);
    }
    if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::tree_item_double_clicked)) {
        return handle_overview_item_activated(source, data);
    }
    if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::tree_item_toggled)) {
        return handle_overview_item_opened(source, data);
    }
    return false;
}

namespace {
constexpr std::uint64_t RELOAD_STEP_COUNT = 6;

constexpr std::uint64_t FIRST_STEP_WEIGHT = 1;

constexpr std::uint64_t INSTANCE_STEP_COUNT = 100;
}

void Editor::remove_scene_object_memento(SceneObjectInstance* instance, std::vector<engine::IntrusivePointer<engine::RefObject>>& mementos,
                                           std::int32_t index) {
    auto created = instance->create_pick_memento(0, static_cast<std::uint32_t>(index));
    auto* const memento = static_cast<SceneObjectMemento*>(created.get());
    if (memento != nullptr) {
        auto* const instance_reference = static_cast<engine::RefObject*>(instance);
        if (selected_pick_object.get() == instance_reference) {
            memento->selected_pick_index = selected_pick_index;
            selected_pick_object.reset();
            selected_pick_index = -1;
        }
        mementos.push_back(std::move(created));
    }
    park->remove_scene_object_instance(index);
}

bool Editor::reload_scene_object_instances(engine::JobState* job, NLSceneObject* scene_object, bool restore_selection) {
    if (scene_object == nullptr || park == nullptr) {
        return false;
    }
    std::vector<engine::IntrusivePointer<engine::RefObject>> mementos;
    auto first_step = job->begin_progress_step(RELOAD_STEP_COUNT);
    first_step.set(FIRST_STEP_WEIGHT, nullptr);
    auto const instance_count = static_cast<std::int32_t>(park->scene_object_instances.size());
    for (auto index = instance_count - 1; index >= 0; --index) {
        auto* const instance = park->scene_object_instance_at(index);
        if (instance->scene_object.get() == scene_object) {
            remove_scene_object_memento(instance, mementos, index);
        }
    }
    engine::prune_expired_weak_references(true);
    auto const initialized = scene_object->initialize(job);
    first_step.set(5, nullptr);
    auto const memento_count = static_cast<std::int32_t>(mementos.size());
    auto second_step = job->begin_progress_step(static_cast<std::uint64_t>(static_cast<std::int64_t>(memento_count)));
    for (auto index = memento_count - 1; index >= 0; --index) {
        second_step.set(FIRST_STEP_WEIGHT, nullptr);
        auto third_step = job->begin_progress_step(INSTANCE_STEP_COUNT);
        third_step.set(99, nullptr);
        auto* const memento = static_cast<SceneObjectMemento*>(mementos[static_cast<std::uint32_t>(index)].get());
        SceneObjectInstanceArguments arguments(memento);
        auto created = scene_object->create_instance(job, &arguments);
        third_step.set(FIRST_STEP_WEIGHT, nullptr);
        auto* const instance = created.get();
        instance->restore_pick_memento(memento);
        if (restore_selection) {
            instance->set_pick_selected(memento->pick_selected, 0);
        }
        auto* const instance_reference = static_cast<engine::RefObject*>(instance);
        if (instance_reference != selected_pick_object.get()) {
            selected_pick_object = engine::IntrusivePointer<engine::RefObject>::retained(instance_reference);
        }
        selected_pick_index = memento->selected_pick_index;
        park->insert_scene_object_instance(static_cast<std::int32_t>(memento->pick_argument), instance);
        instance->update_transform(job);
    }
    return initialized;
}

void Editor::scenery_reload() {
    std::vector<std::shared_ptr<NLSceneObject>> scene_objects;
    engine::JobState job;
    auto const was_modified = is_park_modified();
    auto failed = false;
    if (park != nullptr) {
        WaitCursorScope const wait_cursor(engine::gui::is_initialized());
        for (auto const& instance : park->scene_object_instances) {
            if (!instance->pick_selected(0)) {
                continue;
            }
            auto found = false;
            for (auto const& collected : scene_objects) {
                if (collected == instance->scene_object) {
                    found = true;
                    break;
                }
            }
            if (found) {
                continue;
            }
            scene_objects.push_back(instance->scene_object);
        }
        auto reload_failed = false;
        for (auto const& scene_object : scene_objects) {
            if (!reload_scene_object_instances(&job, scene_object.get(), true)) {
                reload_failed = true;
            }
        }
        scene_objects.clear();
        park->update_changes(nullptr);
        failed = reload_failed;
    }
    engine::show_job_messages(&job, job_message_level);
    auto const modified = is_park_modified();
    if (!modified || was_modified || failed) {
        return;
    }
    if (!is_park_modified()) {
        return;
    }
    clear_park_modified();
    refresh_menu_pending = true;
    refresh_panels();
}

namespace {
constexpr std::uint8_t instantiable_load_flag = 0x8;
}

void Editor::place_scene_object(EditView* edit_view, engine::gui::Point const* point, engine::JobState& job,
                                  std::shared_ptr<NLSceneObject> const& scene_object) {
    if (scene_object.get() == nullptr) {
        return;
    }
    if ((scene_object->load_flags & instantiable_load_flag) == 0) {
        return;
    }
    SceneObjectPlacement placement = {.translation = {.x = 0.0f, .y = 0.0f, .z = 0.0f},
                                      .rotation = {.x = 0.0f, .y = 0.0f, .z = 0.0f},
                                      .scale = {.x = 1.0f, .y = 1.0f, .z = 1.0f}};
    if (scenery_add_on_plane) {
        if (!pick_scenery_surface(edit_view, point, 1, nullptr, &placement.translation, &placement.rotation)) {
            return;
        }
        placement.apply_rotation = true;
        placement.second_placement_mode = true;
        execute_command(&job, AddSceneObjectCommand::create(park.get(), scene_object, &placement).get());
        return;
    }
    if ((scene_object->data.flags & scene_object_flags::LOCK_ON_TERRAIN) == 0) {
        if (!pick_scenery_position(edit_view, point, 1, nullptr, &placement.translation)) {
            return;
        }
        execute_command(&job, AddSceneObjectCommand::create(park.get(), scene_object, &placement).get());
        return;
    }
    float distance = std::numeric_limits<float>::max();
    if (!pick_scenery_terrain_position(edit_view, point, 1, nullptr, &placement.translation, &distance)) {
        return;
    }
    auto const widened_distance = static_cast<double>(distance);
    if (widened_distance > 0.01 && widened_distance < 0.1) {
        placement.second_placement_mode = true;
    }
    execute_command(&job, AddSceneObjectCommand::create(park.get(), scene_object, &placement).get());
}

namespace {
constexpr std::size_t SCENERY_PANEL_INDEX = 1;

constexpr std::uint32_t scene_object_relative_flag = 0x8;

constexpr std::size_t INVALID_REFERENCE_MESSAGE_COUNT = 3;

void attach_scene_object_data(engine::gui::TreeItem* item, std::shared_ptr<NLSceneObject> const& scene_object) {
    engine::IntrusivePointer<EditorSceneryTreeData> const data(new EditorSceneryTreeData);
    data->scene_object = scene_object;
    item->set_user_object(data.get());
}

void attach_instance_data(engine::gui::TreeItem* item, SceneObjectInstance* instance) {
    engine::IntrusivePointer<EditorSceneryTreeData> const data(new EditorSceneryTreeData);
    data->instance = engine::IntrusivePointer<SceneObjectInstance>::retained(instance);
    item->set_user_object(data.get());
}

void describe_scene_object(NLSceneObject const* scene_object, engine::gui::TreeItem* item, std::string& text, std::string& absolute_text,
                           engine::FilePath& relative_path) {
    if ((scene_object->load_flags & scene_object_relative_flag) == 0) {
        scene_object->path.get_text(text);
        absolute_text.assign("!! ");
        absolute_text.append(text.data(), text.size());
        absolute_text.append(" !!");
        item->set_text(absolute_text);
        return;
    }
    {
        auto const park_path = park_file_path();
        park_path.relative_path_via_original(scene_object->path, relative_path);
    }
    relative_path.get_text(text);
    item->set_text(text);
}
}

void Editor::update_scenery_tree_panel() {
    auto* const window = panel_windows[SCENERY_PANEL_INDEX].get();
    if (window == nullptr) {
        return;
    }
    if (!window->shown) {
        auto tree = window->find_tree_view("scenery.tree");
        if (tree.get() != nullptr) {
            tree->set_root(nullptr);
        }
        return;
    }
    std::string text;
    std::string absolute_text;
    engine::FilePath relative_path;
    std::uint32_t dark_red = 0xff00007f;
    std::uint32_t dark_yellow = 0xff007f7f;
    engine::gui::find_skin_color(engine::gui::skin(), "darkRedTextColor", &dark_red);
    engine::gui::find_skin_color(engine::gui::skin(), "darkYellowTextColor", &dark_yellow);
    window->set_view_enabled("lock.button", false);
    window->set_view_enabled("unlock.button", false);
    window->set_view_color("lock.button", dark_red);
    window->set_view_color("unlock.button", dark_red);
    window->set_view_enabled("hide.button", false);
    window->set_view_enabled("unhide.button", false);
    window->set_view_color("hide.button", dark_yellow);
    window->set_view_color("unhide.button", dark_yellow);
    window->set_view_color("unhideall.button", dark_yellow);
    window->set_view_enabled("delete.button", false);
    window->set_view_enabled("properties.button", false);
    window->set_view_enabled("choose.button", false);
    window->set_view_enabled("reload.button", false);
    window->set_view_enabled("edit.button", false);
    window->set_view_enabled("deleteinvalid.button", false);
    auto tree = window->find_tree_view("scenery.tree");
    if (tree.get() != nullptr) {
        auto root = engine::gui::create_tree_item();
        root->text.assign("Scenery");
        auto* const park = this->park.get();
        if (park != nullptr) {
            std::vector<std::shared_ptr<NLSceneObject>> scene_objects;
            park->collect_used_scene_objects(&scene_objects, true);
            auto all_selected = false;
            if (!scene_objects.empty()) {
                all_selected = true;
                for (auto& scene_object : scene_objects) {
                    auto item = engine::gui::create_tree_item();
                    item->open = (scene_object->load_flags >> 2) & 1;
                    attach_scene_object_data(item.get(), scene_object);
                    describe_scene_object(scene_object.get(), item.get(), text, absolute_text, relative_path);
                    root->add_child(item.get());
                    auto item_selected = true;
                    auto item_hidden = true;
                    std::int32_t instance_index = 0;
                    for (auto const& instance : park->scene_object_instances) {
                        if (scene_object != instance->scene_object) {
                            continue;
                        }
                        auto child = engine::gui::create_tree_item();
                        attach_instance_data(child.get(), instance.get());
                        auto const& name = instance_name(instance.get());
                        ++instance_index;
                        if (!name.empty()) {
                            text = name;
                        } else {
                            text.assign("Instance ");
                            text.append(std::to_string(instance_index));
                        }
                        auto const flags = instance->flags;
                        if (has_flag(flags, SceneObjectInstanceFlag::hidden)) {
                            text.append("  (Hidden)");
                            child->inherits_color = false;
                            child->color = dark_yellow;
                        } else if (has_flag(flags, SceneObjectInstanceFlag::locked)) {
                            text.append("  (Locked)");
                            child->inherits_color = false;
                            child->color = dark_red;
                        } else {
                            child->inherits_color = true;
                        }
                        child->set_text(text);
                        child->selected = instance->pick_selected(0);
                        item->add_child(child.get());
                        auto const child_selected = child->selected != 0;
                        item_hidden = item_hidden && has_flag(flags, SceneObjectInstanceFlag::hidden);
                        item_selected = item_selected && child_selected;
                        all_selected = all_selected && child_selected;
                    }
                    item->selected = item_selected ? 1 : 0;
                    if (item_hidden) {
                        item->color = dark_yellow;
                        item->inherits_color = 0;
                    } else {
                        item->inherits_color = 1;
                    }
                }
            }
            root->selected = all_selected ? 1 : 0;
        }
        tree->set_root(root.get());
    }
    update_object_overview_window_buttons();
}

void Editor::update_object_overview_window_buttons() {
    auto* const panel = panel_windows[SCENERY_PANEL_INDEX].get();
    if (panel == nullptr) {
        return;
    }
    auto tree = panel->find_tree_view("scenery.tree");
    if (tree.get() != nullptr) {
        bool selected_instance_found = false;
        bool unselected_instance_found = false;
        bool several_instances = false;
        bool scene_object_found = false;
        bool several_scene_objects = false;
        bool scene_object_with_protocol = false;
        engine::gui::TreeItemIteratorWithFunction iterator;
        iterator.function = [&](engine::gui::TreeItem* item) {
            if (item->selected == 0) {
                return true;
            }
            auto data = item->retained_user_object();
            if (data.get() == nullptr) {
                return true;
            }
            auto* const tree_data = dynamic_cast<EditorSceneryTreeData*>(data.get());
            if (tree_data == nullptr) {
                return true;
            }
            if (tree_data->instance != nullptr) {
                if (selected_instance_found || unselected_instance_found) {
                    several_instances = true;
                }
                if (selected_instance_found) {
                    selected_instance_found = true;
                } else {
                    selected_instance_found = tree_data->instance->pick_selected(0);
                }
                if (unselected_instance_found) {
                    unselected_instance_found = true;
                } else {
                    unselected_instance_found = !tree_data->instance->pick_selected(0);
                }
                return true;
            }
            auto* const scene_object = tree_data->scene_object.get();
            if (scene_object == nullptr) {
                return true;
            }
            if (scene_object_found) {
                several_scene_objects = true;
            }
            scene_object_found = true;
            if (scene_object->path.text[0] == '/') {
                return true;
            }
            if (scene_object->path.protocol_separator() != -1) {
                scene_object_with_protocol = true;
            }
            return true;
        };
        tree->iterate(&iterator);
        auto const instance_state = selected_instance_found || scene_object_found;
        panel->set_view_enabled("lock.button", instance_state);
        panel->set_view_enabled("unlock.button", instance_state);
        panel->set_view_enabled("hide.button", instance_state);
        panel->set_view_enabled("unhide.button", instance_state);
        auto const any_selected = selected_instance_found || unselected_instance_found;
        auto const deletable = any_selected || scene_object_found;
        panel->set_view_enabled("delete.button", deletable);
        panel->set_view_enabled("choose.button", deletable);
        panel->set_view_enabled("reload.button", deletable);
        panel->set_view_enabled("edit.button", scene_object_found && !several_scene_objects && !scene_object_with_protocol);
        panel->set_view_enabled("properties.button", any_selected && !several_instances);
        panel->set_view_enabled("replace.button", instance_state);
    }
    auto relative_scene_object_found = false;
    if (park != nullptr) {
        for (auto const& instance : park->scene_object_instances) {
            if (instance == nullptr) {
                continue;
            }
            if (((instance->scene_object->load_flags) & scene_object_relative_flag) != 0) {
                continue;
            }
            relative_scene_object_found = true;
            break;
        }
    }
    message(EditorMessageIndex::no_invalid_references).satisfied = relative_scene_object_found;
    std::array<EditorMessage*, INVALID_REFERENCE_MESSAGE_COUNT> const delete_invalid_messages = {
        &message(EditorMessageIndex::park_needed), &message(EditorMessageIndex::package_not_editable),
        &message(EditorMessageIndex::no_invalid_references)};
    apply_messages_to_object(panel, "deleteinvalid.button", delete_invalid_messages.data(), delete_invalid_messages.size());
    std::array<EditorMessage*, 2> const unhide_all_messages = {&message(EditorMessageIndex::park_needed),
                                                               &message(EditorMessageIndex::package_not_editable)};
    apply_messages_to_object(panel, "unhideall.button", unhide_all_messages.data(), unhide_all_messages.size());
}

void Editor::on_section_type() {
    if (park == nullptr) {
        return;
    }
    if (coaster == nullptr) {
        return;
    }
    auto* const section = coaster->selected_segment_section();
    if (section == nullptr) {
        return;
    }
    auto const original_type = section->settings.type;
    auto type = original_type;
    auto menu = engine::gui::create_menu_item_menu();
    auto const track = menu->add_text_item("Track");
    track.item->checked = original_type == SectionType::track;
    track.item->action = [&type] { type = SectionType::track; };
    auto const station = menu->add_text_item("Station");
    station.item->checked = original_type == SectionType::station;
    station.item->action = [&type] { type = SectionType::station; };
    auto const lift = menu->add_text_item("Lift");
    lift.item->checked = original_type == SectionType::lift;
    lift.item->action = [&type] { type = SectionType::lift; };
    auto const transport = menu->add_text_item("Transport");
    transport.item->checked = original_type == SectionType::transport;
    transport.item->action = [&type] { type = SectionType::transport; };
    auto const brake = menu->add_text_item("Brake");
    brake.item->checked = original_type == SectionType::brake;
    brake.item->action = [&type] { type = SectionType::brake; };
    auto const storage = menu->add_text_item("Storage");
    storage.item->checked = original_type == SectionType::storage;
    storage.item->action = [&type] { type = SectionType::storage; };
    menu->set_default_item(static_cast<std::uint32_t>(menu->checked_index()));
    engine::gui::PopUpMenu pop_up(menu.get(), nullptr, {.focused = true});
    pop_up.show(0, nullptr);
    menu.reset();
    if (type == original_type) {
        return;
    }
    if (park == nullptr) {
        return;
    }
    if (coaster == nullptr) {
        return;
    }
    auto const coaster_index = park->coaster_index(coaster.get());
    if (coaster_index == -1) {
        return;
    }
    auto command = engine::IntrusivePointer<NLCommand>{new SectionTypeChangeCommand(park.get(), coaster_index, type)};
    commit_reference(command.get());
}

namespace {
constexpr std::size_t MOVE_COMMAND_INDEX = 0;

constexpr std::array MOVE_TYPE_ORDER = {
    PickMoveType::activate, PickMoveType::move_along_heartline, PickMoveType::move_along_center, PickMoveType::move_along_beam,
    PickMoveType::translate_free, PickMoveType::translate_x, PickMoveType::translate_y, PickMoveType::translate_z,
    PickMoveType::translate_frame_free, PickMoveType::translate_frame_x, PickMoveType::translate_frame_y, PickMoveType::translate_frame_z,
    PickMoveType::rotate_free, PickMoveType::rotate_x, PickMoveType::rotate_y, PickMoveType::rotate_z,
    PickMoveType::rotate_frame_x, PickMoveType::rotate_frame_y, PickMoveType::rotate_frame_z,
};
}

void Editor::set_selected_pick_object(engine::RefObject* pick_object) {
    if (selected_pick_object.get() == pick_object) {
        return;
    }
    selected_pick_object = engine::IntrusivePointer<engine::RefObject>::retained(pick_object);
}

void Editor::mark_all_panels_changed() {
    refresh_view_pending = true;
    refresh_second_pending = true;
    refresh_first_pending = true;
    refresh_third_pending = true;
}

void Editor::update_hint_state(EditorModeHint hints) {
    update_mode_hint(hints, ~0ull, false, nullptr, false, nullptr, false, nullptr);
}

PickMoveType Editor::first_supported_move_type(PickObject* object, std::int64_t index) {
    for (auto const move_type : MOVE_TYPE_ORDER) {
        if (object->supports_move_type(move_type, index)) {
            return move_type;
        }
    }
    return PickMoveType::none;
}

void Editor::remember_selected_pick_object(PickObject* object, bool make_primary) {
    QuerySingleSelectedPickObjectIterator iterator;
    PickObject* single = nullptr;
    bool several = false;
    std::int64_t index = -1;
    if (park != nullptr) {
        park->apply_visitor(PickVisitMode::every_pick, &iterator);
        several = iterator.several;
        single = static_cast<PickObject*>(iterator.object);
        index = iterator.index;
    }
    auto* const previous_object = selected_pick_object.get();
    auto const previous_index = selected_pick_index;
    auto const selected = object->pick_selected(0);
    if (make_primary) {
        if (selected) {
            set_selected_pick_object(object);
            selected_pick_index = 0;
        }
    } else if (selected) {
        if (single == object && !several) {
            set_selected_pick_object(object);
            selected_pick_index = index;
        }
    } else if (!several) {
        if (single != nullptr) {
            set_selected_pick_object(single);
        } else {
            selected_pick_object.reset();
        }
        selected_pick_index = single != nullptr ? index : -1;
    }
    if (selected_pick_object.get() == previous_object && selected_pick_index == previous_index) {
        return;
    }
    refresh_view_pending = true;
    obtain_views()->refresh_views();
    redraw_pending = 1;
}

bool Editor::reset_selection() {
    if (park == nullptr) {
        return false;
    }
    auto const reset = park->reset_edit_session();
    selected_pick_object.reset();
    selected_pick_index = -1;
    return reset;
}

bool Editor::select_pick_objects_in_frustum(engine::ViewState const* view_state, engine::Frustum const* frustum, bool deselects, bool includes_locked) {
    QuerySingleSelectedPickObjectIterator iterator;
    bool several_selected = false;
    if (park != nullptr) {
        park->apply_visitor(PickVisitMode::every_pick, &iterator);
        several_selected = iterator.object == nullptr && iterator.several != 0;
    }
    engine::FrustumIntersectionObject const bounds(*frustum);
    EditorSelectPickObjectsInTreeVisitor tree_visitor(view_state, frustum);
    tree_visitor.deselects = deselects;
    tree_visitor.includes_locked = includes_locked;
    engine::visit_scene(&bounds, &tree_visitor);
    EditorSelectPickObjectsInPostArrayVisitor post_array_visitor(view_state, frustum);
    post_array_visitor.deselects = deselects;
    post_array_visitor.includes_locked = includes_locked;
    post_array_visitor.collect(view_state, frustum);
    if (auto* const object = tree_visitor.first_object; object != nullptr) {
        if (several_selected) {
            return true;
        }
        set_selected_pick_object(object);
        selected_pick_index = tree_visitor.first_index;
        return true;
    }
    auto* const object = post_array_visitor.first_object;
    auto const found = object != nullptr;
    if (several_selected || !found) {
        return found;
    }
    set_selected_pick_object(object);
    selected_pick_index = post_array_visitor.first_index;
    return true;
}

bool Editor::hover_pick_object(PickObject* object, std::int64_t index, double distance) {
    if (park == nullptr) {
        hovered_pick_description.clear();
        return false;
    }
    PickObject* hovered = nullptr;
    if (object != nullptr) {
        hovered = static_cast<PickObject*>(const_cast<void*>(object->query_interface(track_point_interface_identifier())));
    }
    bool changed = false;
    if (hovered_pick_object != hovered || hovered_pick_index != index) {
        hovered_pick_object = hovered;
        hovered_pick_index = index;
        {
            engine::JobState job;
            update_first_panel();
            refresh_first_pending = false;
            update_view_panel(&job);
            refresh_view_pending = false;
            update_second_panel();
            refresh_second_pending = false;
            update_third_panel();
            refresh_third_pending = false;
        }
        changed = true;
    }
    if (hovered != nullptr && hovered->describe_pick(index, &hovered_pick_description, distance)) {
        return changed;
    }
    hovered_pick_description.clear();
    return changed;
}

bool Editor::select_modify_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action) {
    remember_edit_view(edit_view);
    auto const shift_pressed = engine::is_key_pressed(engine::KeyCode::shift);
    auto const alt_pressed = engine::is_key_pressed(engine::KeyCode::alt);
    if (action == 0) {
        auto* const rectangle = &selection_rectangle;
        if (rectangle->view != nullptr) {
            engine::Frustum frustum;
            if (rectangle->build_frustum(&frustum) &&
                select_pick_objects_in_frustum(&edit_view->active_view->view_state, &frustum, shift_pressed, alt_pressed)) {
                obtain_views()->refresh_views();
                redraw_pending = 1;
                rectangle->view = nullptr;
            } else {
                auto* const view = std::exchange(rectangle->view, nullptr);
                view->invalidate_content();
                redraw_pending = 1;
            }
            refresh_menu_pending = true;
            mark_all_panels_changed();
            refresh_panels();
            return true;
        }
        if (!tool_drag_active) {
            refresh_menu_pending = true;
            refresh_panels();
            return false;
        }
        auto* const command = pending_commands[MOVE_COMMAND_INDEX].get();
        if (command == nullptr) {
            tool_drag_active = false;
            refresh_menu_pending = true;
            refresh_panels();
            return true;
        }
        static_cast<ModifySelectedPickObjectsCommand*>(command)->store_redo_mementos();
        commit_reference(pending_commands[MOVE_COMMAND_INDEX].get());
        pending_commands[MOVE_COMMAND_INDEX].reset();
        tool_drag_active = false;
        refresh_menu_pending = true;
        mark_all_panels_changed();
        refresh_panels();
        return true;
    }
    hover_view = edit_view;
    auto const multi_select = engine::is_key_pressed(engine::System::shortcut_modifier_key());
    bool selection_changed = false;
    bool handled = false;
    {
        std::int64_t index;
        double distance;
        engine::Vector3<float> position;
        auto pick = pick_object_under_cursor(edit_view, point, &index, &distance, &position);
        if (!alt_pressed && pick.get() != nullptr && pick->pick_locked()) {
            pick.reset();
        }
        auto* const object = pick.get();
        bool started_drag = false;
        if (object != nullptr) {
            pick_hint = object->pick_position(index);
            drag_pivot = pick_hint;
            auto const mode = PickPositionMode::surface;
            auto const picked = pick_editor_position(park.get(), edit_view, &mode, &position, static_cast<float>(point->x), static_cast<float>(point->y), 0.0f);
            if (picked.hit != 0) {
                second_buffer_corner = picked.position;
                first_buffer_corner = picked.position;
                if (object->pick_available(index) != 0) {
                    if (multi_select) {
                        object->set_pick_selected(!object->pick_selected(index), index);
                        remember_selected_pick_object(object, false);
                        selection_changed = true;
                    } else if (!object->pick_selected(index)) {
                        auto* const vertex = shift_pressed ? dynamic_cast<NLVertex*>(object) : nullptr;
                        if (vertex != nullptr) {
                            vertex->select_range_to_nearest_selected();
                        } else {
                            reset_selection();
                            object->set_pick_selected(true, index);
                        }
                        remember_selected_pick_object(object, false);
                        selection_changed = true;
                    }
                }
                pick_move_type = first_supported_move_type(object, index);
                if (pick_move_type == PickMoveType::activate) {
                    object->activate_pick(index);
                    pick_move_type = PickMoveType::none;
                    tool_drag_active = false;
                } else {
                    tool_drag_active = true;
                }
                auto const& camera = edit_view->active_view->view_state.camera;
                auto const normal = engine::normalized(engine::Vector3<float>{.x = -camera.rows[0][2], .y = -camera.rows[1][2], .z = -camera.rows[2][2]});
                auto& plane = drag_plane;
                plane.normal = normal;
                auto const& anchor = first_buffer_corner;
                plane.offset = -(normal.z * anchor.z) - (normal.x * anchor.x + normal.y * anchor.y);
                drag_start_point = *point;
                obtain_views()->refresh_views();
                handled = true;
                started_drag = true;
            }
        }
        if (!started_drag) {
            engine::Vector3<float> origin;
            engine::Vector3<float> direction;
            if (edit_view->pick_ray(static_cast<float>(point->x), static_cast<float>(point->y), origin, direction)) {
                if (!multi_select && !shift_pressed) {
                    if (park != nullptr) {
                        park->reset_edit_session();
                        selected_pick_object.reset();
                        selected_pick_index = -1;
                    }
                    selection_changed = true;
                }
                auto* const rectangle = &selection_rectangle;
                rectangle->view = edit_view;
                rectangle->first_origin = origin;
                rectangle->first_direction = direction;
                rectangle->second_origin = origin;
                rectangle->second_direction = direction;
                obtain_views()->refresh_views();
                handled = true;
            }
        }
        if (handled) {
            redraw_pending = 1;
        }
    }
    refresh_menu_pending = true;
    if (selection_changed) {
        mark_all_panels_changed();
    }
    refresh_panels();
    return handled;
}

void Editor::select_modify_tool_moved(EditView* edit_view, engine::gui::Point const* point, bool pressed, bool shift_pressed, bool shortcut_pressed) {
    remember_edit_view(edit_view);
    auto hints = EditorModeHint::cursor_position;
    if (pressed) {
        auto* const rectangle = &selection_rectangle;
        if (rectangle->view != nullptr) {
            engine::Vector3<float> origin;
            engine::Vector3<float> direction;
            if (edit_view->pick_ray(static_cast<float>(point->x), static_cast<float>(point->y), origin, direction)) {
                rectangle->second_origin = origin;
                rectangle->second_direction = direction;
                edit_view->invalidate_content();
                redraw_pending = 1;
            }
        } else if (!tool_drag_active) {
            hints = every_mode_hint;
        } else if (park != nullptr) {
            auto const pixels = point->x - drag_start_point.x;
            if (pixels != 0 || point->y != drag_start_point.y) {
                auto const mode = PickPositionMode::surface;
                auto const picked = pick_editor_position(park.get(), edit_view, &mode, &pick_hint, static_cast<float>(point->x),
                                                         static_cast<float>(point->y), 0.0f);
                engine::Vector3<float> origin;
                engine::Vector3<float> direction;
                engine::Vector3<float> intersection;
                if (picked.hit != 0) {
                    second_buffer_corner = picked.position;
                    if (edit_view->pick_ray(static_cast<float>(point->x), static_cast<float>(point->y), origin, direction) &&
                        engine::intersect_ray_with_plane(origin, direction, drag_plane, intersection, nullptr) &&
                        pick_move_type != PickMoveType::none) {
                        EditorSnap snap;
                        auto const snapping = edit_view->view_mode.snap;
                        auto const multiplier = shift_pressed ? 10.0 : 1.0;
                        auto const divisor = !shift_pressed && shortcut_pressed ? 10.0 : 1.0;
                        snap.initialize(snapping != 0, multiplier, divisor);
                        auto const& anchor = first_buffer_corner;
                        engine::Vector3<double> delta = {.x = static_cast<double>(intersection.x) - static_cast<double>(anchor.x),
                                                       .y = static_cast<double>(intersection.y) - static_cast<double>(anchor.y),
                                                       .z = static_cast<double>(intersection.z) - static_cast<double>(anchor.z)};
                        auto const move_type = pick_move_type;
                        if (move_type >= PickMoveType::rotate_frame_x && move_type <= PickMoveType::rotate_z) {
                            delta = {.x = engine::radians(rotation_angle_from_pixels(pixels, snapping)), .y = 0.0, .z = 0.0};
                        }
                        auto* command = pending_commands[MOVE_COMMAND_INDEX].get();
                        if (command == nullptr) {
                            engine::Matrix4x3rm<double> frame;
                            if (auto* const last = selected_pick_object.get(); last != nullptr) {
                                frame = static_cast<PickObject*>(last)->pick_frame(selected_pick_index);
                            } else {
                                frame = engine::Matrix4x3rm<double>::identity();
                            }
                            std::int32_t const layer_mask = static_cast<std::int32_t>(edit_view->shortcut_mask);
                            auto const& hint = drag_pivot;
                            engine::Vector3<double> const pivot = {.x = static_cast<double>(hint.x), .y = static_cast<double>(hint.y), .z = static_cast<double>(hint.z)};
                            auto* const created = new ModifySelectedPickObjectsCommand(park.get(), &layer_mask, false, pick_move_type,
                                                                                         hovered_pick_index, &frame, &pivot);
                            pending_commands[MOVE_COMMAND_INDEX].reset(created);
                            command = pending_commands[MOVE_COMMAND_INDEX].get();
                        }
                        (static_cast<ModifySelectedPickObjectsCommand*>(command))->modify(&delta, &snap);
                    }
                }
            }
        }
    } else {
        auto const mode = PickPositionMode::surface;
        auto const picked = pick_editor_position(park.get(), edit_view, &mode, &pick_hint, static_cast<float>(point->x),
                                                 static_cast<float>(point->y), 0.0f);
        bool changed;
        if (picked.hit != 0) {
            second_buffer_corner = picked.position;
            engine::FrustumQuery region;
            bool object_found;
            if (edit_view->query_pick_region(&region, point, &object_found) && region.hits_pick_object) {
                changed = hover_pick_object(static_cast<PickObject*>(region.object), region.index, region.distance);
            } else {
                changed = hover_pick_object(nullptr, -1, 0.0);
            }
        } else {
            changed = hover_pick_object(nullptr, -1, 0.0);
        }
        if (changed) {
            obtain_views()->refresh_views();
            redraw_pending = 1;
        }
    }
    update_hint_state(hints);
    refresh_panels();
}

void Editor::move_selected_pick_objects(engine::Vector3<float> const* direction, float distance) {
    if (pending_commands[MOVE_COMMAND_INDEX] != nullptr) {
        return;
    }
    if (park == nullptr) {
        return;
    }
    EditorSnap snap;
    snap.initialize(false);
    auto const scale = static_cast<double>(distance);
    engine::Vector3<double> delta = {.x = static_cast<double>(direction->x) * scale,
                                   .y = static_cast<double>(direction->y) * scale,
                                   .z = scale * static_cast<double>(direction->z)};
    auto* const view = static_cast<EditView*>(active_edit_view.get());
    if (view != nullptr && view->view_mode.local != 0) {
        engine::Matrix4x3rm<double> frame;
        if (auto* const last = selected_pick_object.get(); last != nullptr) {
            frame = static_cast<PickObject*>(last)->pick_frame(selected_pick_index);
        } else {
            frame = engine::Matrix4x3rm<double>::identity();
        }
        auto const& rows = frame.rows;
        auto const x = direction->x;
        auto const y = direction->y;
        auto const z = direction->z;
        std::size_t column = 3;
        if (x == 1.0f && y == 0.0f && z == 0.0f) {
            column = 0;
        } else if (x == 0.0f && y == 1.0f && z == 0.0f) {
            column = 1;
        } else if (x == 0.0f && y == 0.0f && z == 1.0f) {
            column = 2;
        }
        if (column != 3) {
            auto const axis = engine::normalized(engine::Vector3<double>{.x = rows[0][column], .y = rows[1][column], .z = rows[2][column]});
            delta = {.x = axis.x * scale, .y = axis.y * scale, .z = axis.z * scale};
        }
    }
    std::int32_t const layer_mask = -1;
    auto const identity = engine::Matrix4x3rm<double>::identity();
    engine::Vector3<double> const pivot = {.x = 0.0, .y = 0.0, .z = 0.0};
    auto* const created = new ModifySelectedPickObjectsCommand(park.get(), &layer_mask, true, PickMoveType::translate_free, -1, &identity, &pivot);
    pending_commands[MOVE_COMMAND_INDEX].reset(created);
    auto* const command = static_cast<ModifySelectedPickObjectsCommand*>(pending_commands[MOVE_COMMAND_INDEX].get());
    command->modify(&delta, &snap);
    command->store_redo_mementos();
    commit_reference(pending_commands[MOVE_COMMAND_INDEX].get());
    pending_commands[MOVE_COMMAND_INDEX].reset();
    mark_all_panels_changed();
    obtain_views()->refresh_views();
    redraw_pending = 1;
    update_mode_hint(every_mode_hint, ~0ull, false, nullptr, false, nullptr, false, nullptr);
    refresh_panels();
}

void Editor::select_path_texture(std::int32_t index) {
    auto* const park = this->park.get();
    tool_table->texture_selection.select_texture(park != nullptr ? park->paths.get() : nullptr, index);
}

void Editor::select_marker_area(std::int32_t influence_size) {
    if (terrain_influence_size == influence_size) {
        return;
    }
    terrain_influence_size = influence_size;
    obtain_views()->refresh_views();
    redraw_pending = 1;
    refresh_panels();
}

void Editor::select_terrain_layer(std::int32_t index) {
    auto* const park = this->park.get();
    std::int32_t target = 0;
    std::int32_t current = 0;
    if (park != nullptr && park->terrain != nullptr) {
        auto const count = park->terrain->layer_count;
        auto const last = count - 1;
        target = count > index ? index : last;
        if (count == 0) {
            current = -1;
        } else {
            auto const stored = terrain_layer_index;
            auto const limited = stored < last ? stored : last;
            current = stored > 0 ? limited : 0;
        }
    } else {
        target = index < -1 ? index : -1;
        current = -1;
    }
    terrain_layer_index = current;
    if (target != current) {
        terrain_layer_index = target;
        refresh_menu_pending = true;
    }
    refresh_panels();
}

void Editor::select_coaster_index(std::int32_t index) {
    auto* const park = this->park.get();
    if (park == nullptr) {
        return;
    }
    engine::IntrusivePointer<NLCoaster> coaster;
    auto const entry_index = index - 1;
    auto const& coaster_entries = profile_lists.coaster_entries;
    if (entry_index >= 0 && static_cast<std::uint64_t>(static_cast<std::uint32_t>(index)) <= coaster_entries.size()) {
        auto const coaster_index = coaster_entries[static_cast<std::size_t>(entry_index)].type;
        if (coaster_index >= 0 && coaster_index < static_cast<std::int32_t>(park->coasters.size())) {
            coaster = park->retain_coaster(coaster_index);
        }
    }
    auto const changed = set_coaster(coaster.get());
    coaster.reset();
    if (!changed) {
        return;
    }
    if (!is_park_modified()) {
        set_park_modified();
    }
    refresh_menu_pending = true;
    refresh_panels();
}

void Editor::select_initial_view(std::int32_t index) {
    if (index < 0) {
        return;
    }
    auto* const park = this->park.get();
    if (park == nullptr) {
        return;
    }
    auto view = InitialView::ride_first_train;
    if (static_cast<std::uint32_t>(index) <= static_cast<std::uint32_t>(InitialView::walk)) {
        view = static_cast<InitialView>(index);
    }
    auto* created = new ParkSetInitialViewCommand(park);
    created->view = view;
    created->set_name("Set Initial View");
    auto command = engine::IntrusivePointer<NLCommand>{created};
    commit_reference(command.get());
}

engine::IntrusivePointer<NLCoaster> Editor::retain_coaster() {
    return coaster;
}

engine::IntrusivePointer<NLCoaster> Editor::retain_first_listed_coaster() {
    engine::IntrusivePointer<NLCoaster> result;
    auto* const park = this->park.get();
    if (park == nullptr) {
        return result;
    }
    auto const& entries = profile_lists.coaster_entries;
    if (entries.empty()) {
        return result;
    }
    auto const index = entries.front().type;
    if (index < 0 || index >= static_cast<std::int32_t>(park->coasters.size())) {
        return result;
    }
    result = park->retain_coaster(index);
    return result;
}

void Editor::notify(ObservedObject* observed, std::int32_t change) {
    ASSERT(park != nullptr);
    if (park.get() != observed) {
        return;
    }
    if (change == 1) {
        update_undo_redo_menu();
        return;
    }
    if (change != 0) {
        return;
    }
    if (!is_park_modified()) {
        set_park_modified();
        refresh_menu_pending = true;
        refresh_panels();
    }
    auto const previous_changes = park->previous_changes;
    if (has_flag(previous_changes, ParkChange::environment)) {
        park->update_rendered(false, true);
        mark_reflection_cube_map_outdated();
    }
    if (command_group_depth != 0) {
        return;
    }
    auto const& coasters = park->coasters;
    auto const has_changed_coaster = std::any_of(coasters.begin(), coasters.end(), [](auto const& coaster) { return coaster->changes != 0; });
    if (has_changed_coaster) {
        refresh_first_pending = true;
    }
    refresh_view_pending = true;
    if (has_flag(previous_changes, ParkChange::paths)) {
        refresh_third_pending = true;
    }
    obtain_views()->refresh_views();
    refresh_menu_pending = true;
    redraw_pending = 1;
    refresh_panels();
}

void Editor::refresh_coaster_state() {
    if (is_park_modified()) {
        return;
    }
    set_park_modified();
    refresh_menu_pending = true;
    refresh_panels();
}

void Editor::commit_pending_changes() {
    obtain_views()->refresh_views();
    redraw_pending = 1;
}

void Editor::open_scenery_object(engine::FilePath const* path) {
    if (path->text == scenery_path.text) {
        return;
    }
    scenery_path.assign(*path);
    update_scenery_object();
    refresh_menu_pending = true;
    refresh_panels();
}

namespace {
constexpr std::int32_t reload_shortcut_modifier = 0xae;

void load_side_window(engine::gui::HidingWindowPointer<engine::gui::Window>& slot, engine::IntrusivePointer<engine::RefObject> const& callback,
                      engine::FilePath const& path) {
    slot = engine::gui::load_window_file(path, callback.get(), nullptr);
    slot->set_focuses_default_view(false);
}
}

void Editor::fit_scroll_view_content(engine::gui::Window* window) {
    auto scroll_view = window->find_scroll_view("scrollview");
    if (scroll_view == nullptr) {
        auto* const content = window->content_view_object();
        if (content != nullptr && !content->child_views.empty()) {
            scroll_view = engine::IntrusivePointer<engine::gui::ScrollView>::retained(content->child_view_at(0)->as_scroll_view());
        }
        if (scroll_view == nullptr) {
            engine::log_error("Scroll View not found!\n");
            return;
        }
    }
    if (scroll_view->child_views.size() != 1) {
        engine::log_error("Scroll View must have exactly one view!\n");
        return;
    }
    auto const document = scroll_view->child_view_at(0);
    std::int32_t content_height = 0;
    document->iterate_while([&](engine::gui::View* const& view) {
        if (view == document.get() || (view->flags & static_cast<std::uint32_t>(engine::gui::ViewFlag::visible)) == 0) {
            return true;
        }
        for (auto* ancestor = view->parent_view; ancestor != nullptr; ancestor = ancestor->parent_view) {
            auto const* const nested = ancestor->as_scroll_view();
            if (nested != nullptr && nested != scroll_view.get()) {
                return true;
            }
        }
        if (view->as_radio_button_group_view() != nullptr) {
            return true;
        }
        auto const bottom = window->window_to_view(document.get(), window->view_to_window(view, {.x = 0, .y = view->rect.height}));
        content_height = std::max(content_height, bottom.y);
        return true;
    });
    content_height += static_cast<std::int32_t>(std::ceil(engine::gui::scale() * 5.0f));
    document->set_preferred_size(document->preferred_size.width, content_height);
}

engine::gui::Window* Editor::create_coaster_side_window() {
    if (coaster_window != nullptr) {
        return coaster_window.get();
    }
    engine::IntrusivePointer<engine::RefObject> const callback(create_event_callback(&Editor::handle_gui_event));
    {
        engine::FilePath const path("base:data/gui/editor/coaster/coasterwindow.xml");
        load_side_window(coaster_window, callback, path);
    }
    apply_window_icons(coaster_window.get());
    refresh_coaster_window();
    fit_scroll_view_content(coaster_window.get());
    return coaster_window.get();
}

engine::gui::Window* Editor::create_track_side_window() {
    if (track_window != nullptr) {
        return track_window.get();
    }
    engine::IntrusivePointer<engine::RefObject> const callback(create_event_callback(&Editor::handle_gui_event));
    {
        engine::FilePath const path("base:data/gui/editor/track/trackwindow.xml");
        load_side_window(track_window, callback, path);
    }
    apply_window_icons(track_window.get());
    fit_scroll_view_content(track_window.get());
    return track_window.get();
}

engine::gui::Window* Editor::create_element_side_window() {
    if (element_window != nullptr) {
        return element_window.get();
    }
    engine::IntrusivePointer<engine::RefObject> const callback(create_event_callback(&Editor::handle_gui_event));
    {
        engine::FilePath const path("base:data/gui/editor/element/elementwindow.xml");
        load_side_window(element_window, callback, path);
    }
    apply_window_icons(element_window.get());
    fit_scroll_view_content(element_window.get());
    return element_window.get();
}

engine::gui::Window* Editor::create_supports_side_window() {
    if (supports_window != nullptr) {
        return supports_window.get();
    }
    engine::IntrusivePointer<engine::RefObject> const callback(create_event_callback(&Editor::handle_gui_event));
    {
        engine::FilePath const path("base:data/gui/editor/supports/supportswindow.xml");
        load_side_window(supports_window, callback, path);
    }
    apply_window_icons(supports_window.get());
    fit_scroll_view_content(supports_window.get());
    return supports_window.get();
}

engine::gui::Window* Editor::create_terrain_side_window() {
    if (terrain_window != nullptr) {
        return terrain_window.get();
    }
    engine::IntrusivePointer<engine::RefObject> const callback(create_event_callback(&Editor::handle_gui_event));
    {
        engine::FilePath const path("base:data/gui/editor/terrain/terrainwindow.xml");
        load_side_window(terrain_window, callback, path);
    }
    apply_window_icons(terrain_window.get());
    auto const append_tooltip = [](engine::gui::View& view, char const* text) {
        auto tooltip = view.tooltip;
        if (!tooltip.empty()) {
            tooltip.append(". ");
        }
        tooltip.append(text);
        view.set_tooltip(tooltip);
    };
    auto slider = terrain_window->find_slider_view("edit.terrain.intensity.slider");
    if (slider.get() != nullptr) {
        slider->set_integer_values(true);
        slider->set_range(1.0, 15.0);
        slider->set_integer_value(terrain_intensity);
        append_tooltip(*slider, "Use scroll wheel and Shift to change while in affected edit mode");
    }
    fit_scroll_view_content(terrain_window.get());
    slider = terrain_window->find_slider_view("edit.terrain.markerarea.slider");
    if (slider.get() != nullptr) {
        slider->set_integer_values(true);
        slider->set_range(1.0, 50.0);
        append_tooltip(*slider, "Use scroll wheel and Cmd to change while in affected edit mode");
    }
    terrain_window->set_view_integer("edit.terrain.markerarea.slider", terrain_influence_size);
    refresh_terrain_tools();
    return terrain_window.get();
}

engine::gui::Window* Editor::create_scenery_side_window() {
    if (scenery_window != nullptr) {
        return scenery_window.get();
    }
    engine::IntrusivePointer<engine::RefObject> const callback(create_event_callback(&Editor::handle_gui_event));
    {
        engine::FilePath const path("base:data/gui/editor/scenery/scenerywindow.xml");
        load_side_window(scenery_window, callback, path);
    }
    apply_window_icons(scenery_window.get());
    fit_scroll_view_content(scenery_window.get());
    auto reload_view = scenery_window->find_view("edit.scenery.reload");
    if (reload_view.get() != nullptr) {
        reload_view->set_shortcut_keys(0x72, reload_shortcut_modifier, 0);
        std::string tooltip = reload_view->tooltip;
        reload_view->format_shortcut_keys_into_tooltip();
        if (!tooltip.empty()) {
            std::string const shortcut = reload_view->tooltip;
            tooltip.append(". Short Cut = ");
            tooltip.append(shortcut);
            reload_view->set_tooltip(tooltip);
        }
    }
    return scenery_window.get();
}

engine::gui::Window* Editor::create_scripting_side_window() {
    if (scripting_window != nullptr) {
        return scripting_window.get();
    }
    engine::IntrusivePointer<engine::RefObject> const callback(create_event_callback(&Editor::handle_gui_event));
    {
        engine::FilePath const path("base:data/gui/editor/scripting/scriptingwindow.xml");
        load_side_window(scripting_window, callback, path);
    }
    fit_scroll_view_content(scripting_window.get());
    return scripting_window.get();
}

engine::gui::Window* Editor::create_paths_side_window() {
    if (paths_window != nullptr) {
        return paths_window.get();
    }
    auto const imperial = unit_system()->is_imperial();
    {
        FlagGuard const path_width_lock(path_width_locked);
        engine::IntrusivePointer<engine::RefObject> const callback(create_event_callback(&Editor::handle_gui_event));
        {
            engine::FilePath const path("base:data/gui/editor/paths/pathswindow.xml");
            load_side_window(paths_window, callback, path);
        }
        apply_window_icons(paths_window.get());
        Paths paths;
        auto* const selection = &tool_table->texture_selection;
        {
            auto const list = paths_window->find_list_view("edit.path.textures.list");
            if (list.get() != nullptr) {
                auto const index = paths.fill_path_texture_list(selection, list.get());
                list->set_selected_index(index, true);
                load_texture_lists();
            }
        }
        {
            auto const list = paths_window->find_list_view("edit.path.curbstyle.list");
            if (list.get() != nullptr) {
                auto const index = paths.fill_curb_style_list(selection, list.get());
                list->set_selected_index(index, true);
            }
        }
        {
            auto const slider = paths_window->find_slider_view("edit.path.width.slider");
            if (slider.get() != nullptr) {
                auto const option_count = PathTextureSelection::width_option_count(imperial);
                slider->set_integer_values(true);
                slider->set_range(0.0, static_cast<double>(option_count - 1));
                slider->set_integer_value(0);
            }
        }
        {
            auto const text_field = paths_window->find_text_field_view("edit.path.width.textfield");
            if (text_field.get() != nullptr) {
                auto const minimum = imperial ? 3.28084f : 1.0f;
                auto const maximum = imperial ? 65.6168f : 20.0f;
                text_field->set_number_range(static_cast<double>(minimum), static_cast<double>(maximum));
            }
        }
        {
            auto const group = paths_window->find_radio_button_group_view("edit.path.curvedmode.radiogroup");
            if (group.get() != nullptr) {
                group->set_integer_value(selection->curved_mode);
            }
        }
        {
            auto const group = paths_window->find_radio_button_group_view("edit.path.endmode.radiogroup");
            if (group.get() != nullptr) {
                group->set_integer_value(selection->end_mode);
            }
        }
        {
            auto const check_box = paths_window->find_check_box_view("edit.path.adjustterrain.checkbox");
            if (check_box.get() != nullptr) {
                check_box->set_boolean_value(selection->adjust_terrain);
            }
        }
        {
            auto const check_box = paths_window->find_check_box_view("edit.path.changewidth.checkbox");
            if (check_box.get() != nullptr) {
                check_box->set_boolean_value(selection->change_width);
            }
        }
    }
    auto const width = PathTextureSelection::default_width(imperial);
    set_path_width(PathWidthSource::refresh, PathTextureSelection::nearest_width_option(imperial, width), width);
    fit_scroll_view_content(paths_window.get());
    return paths_window.get();
}

void Editor::refresh_paths_side_window() {
    auto const selection = tool_table->texture_selection;
    auto* const window = create_paths_side_window();
    tool_table->texture_selection = selection;
    if (window == nullptr) {
        return;
    }
    set_path_width(PathWidthSource::selection, 0, 0.0f);
    FlagGuard const path_width_lock(path_width_locked);
    if (auto const group = window->find_radio_button_group_view("edit.path.endmode.radiogroup"); group != nullptr) {
        group->set_integer_value(selection.end_mode);
    }
    for (auto const& [identifier, index] : {std::pair{"edit.path.curbstyle.list", selection.curb_style}, std::pair{"edit.path.textures.list", selection.texture_index}}) {
        auto const list = window->find_list_view(identifier);
        if (list != nullptr && index < list->items.size()) {
            list->set_selected_index(index, true);
        }
    }
}

void Editor::update_scenery_object() {
    engine::JobState job;
    auto* const window = create_scenery_side_window();
    engine::FilePath relative_path;
    std::string text;
    if (park != nullptr) {
        auto const park_path = park_file_path();
        park_path.relative_path_via_original(scenery_path, relative_path);
        relative_path.get_text(text);
    }
    window->set_view_string("edit.scenery.curobj.textfield", text.c_str());
    engine::gui::PreviewInformation information;
    auto loaded = false;
    if (!scenery_path.text.empty()) {
        auto const preview_loader = engine::IntrusivePointer<engine::RefObject>{new SceneryPreviewLoader(false)};
        loaded = static_cast<engine::gui::PreviewLoader*>(preview_loader.get())->read_information(job, scenery_path, information);
    }
    auto image_view = window->find_image_view("edit.scenery.curobj.image");
    if (image_view.get() == nullptr) {
        return;
    }
    image_view->set_keep_proportions(true);
    if (loaded && information.bitmap.get() != nullptr) {
        auto const image = engine::gui::make_image_bitmap(information.bitmap.get(), true);
        image_view->set_image(image.get());
        return;
    }
    image_view->set_image(nullptr);
}

void Editor::add_special_track_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action) {
    if (park == nullptr || action == 0) {
        return;
    }
    auto* const coaster = this->coaster.get();
    if (coaster == nullptr) {
        return;
    }
    if (chosen_special_track_type == SpecialTrackType::none) {
        return;
    }
    auto const extra_distance = static_cast<float>(coaster->style->above_terrain_vertex_height);
    auto const mode = PickPositionMode::closest_object | PickPositionMode::snap;
    auto const pick = pick_editor_position(park.get(), edit_view, &mode, &pick_hint, static_cast<float>(point->x), static_cast<float>(point->y),
                                           extra_distance);
    if (pick.hit == 0) {
        return;
    }
    second_buffer_corner = pick.position;
    pick_hint = pick.position;
    auto const position = widened(second_buffer_corner);
    auto* const park = this->park.get();
    auto const coaster_index = park->coaster_index(this->coaster.get());
    engine::Vector3<double> const rotation = {.x = 0.0, .y = 0.0, .z = 0.0};
    {
        auto command = create_add_special_track_command(park, coaster_index, chosen_special_track_type, position, rotation);
        commit_reference(command.get());
    }
    set_tool_mode(EditorToolMode::select_modify);
    refresh_panels();
}

void Editor::on_split_up() {
    engine::JobState job;
    if (park == nullptr) {
        return;
    }
    if (coaster == nullptr) {
        return;
    }
    auto const track_count = static_cast<std::int32_t>(coaster->custom_tracks.size());
    for (std::int32_t track_index = 0; track_index < track_count; ++track_index) {
        auto* const track = coaster->custom_track_at(track_index);
        auto const vertex_count = static_cast<std::int32_t>(track->vertices.size());
        for (std::int32_t vertex_index = 0; vertex_index < vertex_count; ++vertex_index) {
            if (!track->vertex(vertex_index)->pick_selected(0)) {
                continue;
            }
            auto* const park = this->park.get();
            auto const coaster_index = park->coaster_index(coaster.get());
            auto command = engine::IntrusivePointer<NLCommand>{new SplitupCustomTrackCommand(park, coaster_index, track_index, vertex_index)};
            execute_command(&job, command.get());
            return;
        }
    }
    auto const special_track_count = static_cast<std::int32_t>(coaster->special_tracks.size());
    for (std::int32_t special_track_index = 0; special_track_index < special_track_count; ++special_track_index) {
        auto* const special_track = coaster->special_track_at_index(special_track_index);
        auto const socket_count = static_cast<std::int32_t>(special_track->previous_connections.size());
        for (std::int32_t socket_index = 0; socket_index < socket_count; ++socket_index) {
            if (!checked_connection(special_track->previous_connections, socket_index).is_selected()) {
                continue;
            }
            auto* const park = this->park.get();
            auto const coaster_index = park->coaster_index(coaster.get());
            auto command = engine::IntrusivePointer<NLCommand>{new SplitupPlugSocketCommand(park, coaster_index, special_track_index, socket_index, false)};
            execute_command(&job, command.get());
            return;
        }
        auto const plug_count = static_cast<std::int32_t>(special_track->next_connections.size());
        for (std::int32_t plug_index = 0; plug_index < plug_count; ++plug_index) {
            if (!checked_connection(special_track->next_connections, plug_index).is_selected()) {
                continue;
            }
            auto* const park = this->park.get();
            auto const coaster_index = park->coaster_index(coaster.get());
            auto command = engine::IntrusivePointer<NLCommand>{new SplitupPlugSocketCommand(park, coaster_index, special_track_index, plug_index, true)};
            execute_command(&job, command.get());
            return;
        }
    }
}

namespace {
constexpr std::int32_t FREE_NODE_SLOT_LEVEL = 1;

constexpr std::uint32_t BEAM_PICK_LAYER_MASK = 8;

constexpr auto BEAM_SIZE_LOWER_LIMIT = 0.01f;

constexpr auto BEAM_SIZE_UPPER_LIMIT = 2.0f;
}

SupportBeamParameters Editor::beam_parameters_from_settings(SupportHandle const& start, SupportHandle const& end) const {
    auto const& settings = support_settings;
    auto const size = settings.beam_size;
    auto flags = support_flags_from_properties(settings.color_mode) | support_flags_from_lod(settings.beam_lod_priority);
    if (settings.absolute_roll) {
        flags |= SupportFlag::absolute_roll;
    }
    if (settings.dims_tunnel) {
        flags |= SupportFlag::dims_tunnel;
    }
    return {.start = start,
            .end = end,
            .type = settings.beam_type,
            .size = {.x = engine::clamped(size.x, BEAM_SIZE_LOWER_LIMIT, BEAM_SIZE_UPPER_LIMIT), .y = engine::clamped(size.y, BEAM_SIZE_LOWER_LIMIT, BEAM_SIZE_UPPER_LIMIT)},
            .flags = flags,
            .color = settings.color,
            .rotation = engine::radians(settings.beam_rotation_degrees),
            .start_extension = settings.start_extension,
            .end_extension = settings.end_extension,
            .beam_offset = settings.beam_offset,
            .start_height_offset = settings.start_height_offset,
            .end_height_offset = settings.end_height_offset};
}

void Editor::remember_picked_position(engine::Vector3<float> const& position, engine::Vector3<float>* result) {
    second_buffer_corner = position;
    pick_hint = position;
    if (park != nullptr) {
        park->reset_edit_session();
        selected_pick_object.reset();
        selected_pick_index = -1;
    }
    *result = pick_hint;
}

bool Editor::pick_support_node_position(EditView* edit_view, engine::gui::Point const* point, std::int32_t action, std::uint8_t const*,
                                          engine::Vector3<float>* position) {
    if (action == 0) {
        return false;
    }
    if (coaster == nullptr) {
        return false;
    }
    if (!confirm_view_display(edit_view, EditViewLayer::supports | EditViewLayer::support_nodes, false)) {
        return false;
    }
    auto const mode = PickPositionMode::closest_object | PickPositionMode::snap;
    auto const pick = pick_editor_position(park.get(), edit_view, &mode, &pick_hint, static_cast<float>(point->x), static_cast<float>(point->y),
                                           0.25f);
    if (pick.hit == 0) {
        return false;
    }
    remember_picked_position(pick.position, position);
    return true;
}

bool Editor::pick_footer_position(EditView* edit_view, engine::gui::Point const* point, std::int32_t action, std::uint8_t const*,
                                    engine::Vector3<float>* position) {
    if (action == 0) {
        return false;
    }
    if (coaster == nullptr) {
        return false;
    }
    if (!confirm_view_display(edit_view, EditViewLayer::supports, false)) {
        return false;
    }
    auto const mode = PickPositionMode::terrain_tile | PickPositionMode::closest_object | PickPositionMode::snap;
    auto const pick = pick_editor_position(park.get(), edit_view, &mode, &pick_hint, static_cast<float>(point->x), static_cast<float>(point->y),
                                           0.1f);
    if (pick.hit == 0) {
        return false;
    }
    remember_picked_position(pick.position, position);
    return true;
}

void Editor::add_support_node_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action, std::uint8_t const*,
                                            BeamNodeType node_type) {
    if (action == 0) {
        return;
    }
    if (coaster == nullptr) {
        return;
    }
    if (!confirm_view_display(edit_view, EditViewLayer::supports | EditViewLayer::support_nodes, false)) {
        return;
    }
    std::int64_t index;
    double distance;
    engine::Vector3<float> hit_position;
    auto const pick = pick_object_under_cursor(edit_view, point, &index, &distance, &hit_position);
    if (pick.get() == nullptr) {
        return;
    }
    auto* const picked_support = pick->pick_at(index);
    if (picked_support == nullptr) {
        return;
    }
    auto* const beam = picked_support->query_as_beam();
    if (beam == nullptr) {
        return;
    }
    pick_hint = hit_position;
    auto const relative_position = beam->closest_relative_position(hit_position);
    reset_selection();
    auto* const park = this->park.get();
    auto const coaster_index = park->coaster_index(coaster.get());
    auto const handle = coaster->supports->to_handle(beam);
    auto command = AddBeamNodeCommand::create(park, coaster_index, &handle, relative_position, node_type);
    commit_reference(command.get());
}

void Editor::add_free_node_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action) {
    if (park == nullptr) {
        return;
    }
    if (coaster == nullptr) {
        return;
    }
    engine::Vector3<float> position;
    if (!pick_support_node_position(edit_view, point, action, nullptr, &position)) {
        return;
    }
    auto* const park = this->park.get();
    auto const coaster_index = park->coaster_index(coaster.get());
    SupportFlag const slot_bits = support_flags_from_properties(FREE_NODE_SLOT_LEVEL);
    auto command = AddFreeNodeCommand::create(park, coaster_index, &position, &slot_bits, false);
    commit_reference(command.get());
}

void Editor::add_footer_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action) {
    if (park == nullptr) {
        return;
    }
    engine::Vector3<float> position;
    if (!pick_footer_position(edit_view, point, action, nullptr, &position)) {
        return;
    }
    auto const& settings = support_settings;
    auto slot_bits = support_flags_from_properties(settings.color_mode);
    if (settings.dims_tunnel) {
        slot_bits |= SupportFlag::dims_tunnel;
    }
    auto* const park = this->park.get();
    auto const coaster_index = park->coaster_index(coaster.get());
    auto const rotation = engine::radians(settings.footer_rotation_degrees);
    auto command = AddFooterNodeCommand::create(park, coaster_index, &position, rotation, settings.footer_height_offset, settings.footer_base_style,
                                                  settings.footer_connection_style, settings.color, &slot_bits, false);
    commit_reference(command.get());
}

void Editor::add_beam_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action) {
    if (coaster == nullptr) {
        return;
    }
    if (!confirm_view_display(edit_view, EditViewLayer::supports | EditViewLayer::support_nodes, false)) {
        return;
    }
    auto const mask = edit_view->shortcut_mask;
    if (action != 0) {
        beam_start_handle.reset();
        auto const saved_mask = edit_view->shortcut_mask;
        edit_view->shortcut_mask = BEAM_PICK_LAYER_MASK;
        std::int64_t index;
        double distance;
        engine::Vector3<float> hit_position;
        auto const pick = pick_object_under_cursor(edit_view, point, &index, &distance, &hit_position);
        edit_view->shortcut_mask = saved_mask;
        if (pick.get() == nullptr) {
            return;
        }
        pick_hint = pick->pick_position(index);
        auto* const picked_support = pick->pick_at(index);
        if (picked_support == nullptr) {
            return;
        }
        auto* const node = picked_support->picked_node();
        if (node == nullptr) {
            return;
        }
        beam_start_handle = std::make_unique<SupportHandle>(coaster->supports->to_handle(node));
        SupportBeamFrames frames;
        first_buffer_corner = node->position(&frames);
        pick_hint = first_buffer_corner;
        second_buffer_corner = first_buffer_corner;
        return;
    }
    if (beam_start_handle == nullptr) {
        return;
    }
    edit_view->shortcut_mask = BEAM_PICK_LAYER_MASK;
    std::int64_t index;
    double distance;
    engine::Vector3<float> hit_position;
    auto const pick = pick_object_under_cursor(edit_view, point, &index, &distance, &hit_position);
    edit_view->shortcut_mask = mask;
    [&] {
        if (pick.get() == nullptr) {
            return;
        }
        pick_hint = pick->pick_position(index);
        auto* const picked_support = pick->pick_at(index);
        if (picked_support == nullptr) {
            return;
        }
        auto* const node = picked_support->picked_node();
        if (node == nullptr) {
            return;
        }
        auto* const supports = coaster->supports.get();
        auto const end_handle = supports->to_handle(node);
        std::string error;
        if (!supports->validate_beam_nodes(false, *beam_start_handle, end_handle, false, &error, nullptr, nullptr)) {
            if (!error.empty()) {
                engine::log_notice("Add Beam: %s\n", error.c_str());
            }
            return;
        }
        auto const parameters = beam_parameters_from_settings(*beam_start_handle, end_handle);
        auto* const park = this->park.get();
        auto const coaster_index = park->coaster_index(coaster.get());
        auto command = AddBeamCommand::create(park, coaster_index, &parameters, false, false);
        commit_reference(command.get());
    }();
    beam_start_handle.reset();
    refresh_second_pending = true;
    edit_view->invalidate_content();
    redraw_pending = 1;
    refresh_panels();
}

namespace {
constexpr std::size_t SUPPORT_PANEL_INDEX = 11;

constexpr std::int32_t VISIBLE_PARAMETER_LIMIT = 3;

constexpr std::size_t IDENTIFIER_BUFFER_SIZE = 0x100;

constexpr std::int32_t rail_connector_prefab_kind = 1;

constexpr auto POSITIVE_ROUNDING = 0.5;

constexpr auto NEGATIVE_ROUNDING = -0x1.ffffffffffffcp-2;

using ParameterIdentifier = std::array<char, IDENTIFIER_BUFFER_SIZE>;

struct PrefabParameterEnumValueExtraData : engine::RefObject {
    std::int32_t value = 0;
};

ParameterIdentifier parameter_identifier(char const* format, std::int32_t index) {
    ParameterIdentifier buffer;
    std::snprintf(buffer.data(), buffer.size(), format, index);
    return buffer;
}

std::int32_t enumeration_index(std::vector<SupportTemplateEnumValue> const& values, double value) {
    if (values.empty()) {
        return -1;
    }
    auto const target = static_cast<std::int32_t>(value + (value >= 0.0 ? POSITIVE_ROUNDING : NEGATIVE_ROUNDING));
    std::int32_t index = 0;
    for (auto const& entry : values) {
        if (entry.value == target) {
            return index;
        }
        ++index;
    }
    return 0;
}

void populate_enumeration(engine::gui::ComboBoxView* combo, SupportTemplateParameter const& parameter, double value) {
    combo->clear_items(false);
    auto selected = -1;
    auto found = false;
    auto index = 0;
    auto const& values = parameter.enum_values;
    if (!values.empty()) {
        auto const target = static_cast<std::int32_t>(value + (value >= 0.0 ? POSITIVE_ROUNDING : NEGATIVE_ROUNDING));
        for (auto const& entry : values) {
            auto item = engine::gui::ListItem::create_with_text(&entry.text);
            engine::IntrusivePointer<PrefabParameterEnumValueExtraData> const object(new PrefabParameterEnumValueExtraData);
            object->value = entry.value;
            item->set_user_object(object.get());
            combo->insert_item(std::move(item), false);
            auto const matches = entry.value == target;
            if (matches && !found) {
                selected = index;
            }
            found = matches || found;
            ++index;
        }
        if (!found) {
            selected = 0;
        }
    }
    combo->select_item(selected, false);
    combo->refresh_items();
}

void select_enumeration(engine::gui::Window* panel, std::int32_t index, SupportTemplateParameter const& parameter, double value) {
    if (parameter.type != SupportParameterType::enumeration) {
        return;
    }
    auto const identifier = parameter_identifier("param%d.combobox", index);
    auto combo = panel->find_combo_box_view(identifier.data());
    if (combo.get() == nullptr) {
        return;
    }
    combo->select_item(enumeration_index(parameter.enum_values, value), true);
}
}

void Editor::fill_parameter_views(engine::gui::Window* panel, SupportPrefab const* prefab, std::array<double, 3> const& values, std::string& label) {
    auto const parameter_count = prefab->parameter_count;
    auto const shown_count = parameter_count < VISIBLE_PARAMETER_LIMIT ? parameter_count : VISIBLE_PARAMETER_LIMIT;
    if (parameter_count >= 1) {
        auto const loop_end = shown_count > 1 ? shown_count : 1;
        for (std::int32_t index = 0; index != loop_end; ++index) {
            auto const label_identifier = parameter_identifier("param%d.label", index);
            panel->set_view_visible(label_identifier.data(), true);
            auto const& parameter = prefab->parameters[static_cast<std::size_t>(index)];
            label = parameter.label;
            label.push_back(':');
            panel->set_view_text_string(label_identifier.data(), &label);
            auto const combo_identifier = parameter_identifier("param%d.combobox", index);
            auto combo = panel->find_combo_box_view(combo_identifier.data());
            if (combo.get() == nullptr) {
                continue;
            }
            auto const is_enumeration = parameter.type == SupportParameterType::enumeration;
            if (is_enumeration) {
                populate_enumeration(combo.get(), parameter, values[static_cast<std::size_t>(index)]);
            }
            combo->set_visible(is_enumeration);
        }
    }
    if (parameter_count > 2) {
        return;
    }
    for (auto index = shown_count; index != VISIBLE_PARAMETER_LIMIT; ++index) {
        panel->set_view_visible(parameter_identifier("param%d.label", index).data(), false);
        panel->set_view_visible(parameter_identifier("param%d.combobox", index).data(), false);
    }
}

void Editor::refresh_prefab_preview(engine::gui::Window* panel, engine::JobState& job, engine::FilePath const& prefab_path, SupportPrefab const* prefab,
                            std::array<double, 3> const& values, std::string& label) {
    engine::gui::PreviewInformation information;
    auto loaded = false;
    if (!prefab_path.text.empty()) {
        auto loader = engine::IntrusivePointer<engine::RefObject>{new SupportPrefabPreviewLoader(false)};
        loaded = static_cast<engine::gui::PreviewLoader*>(loader.get())->read_information(job, prefab_path, information);
    }
    auto image = panel->find_image_view("prefab.image");
    if (image.get() != nullptr) {
        image->set_keep_proportions(true);
        engine::IntrusivePointer<engine::gui::ImageBitmap> bitmap_image;
        if (loaded && information.bitmap.get() != nullptr) {
            bitmap_image = engine::gui::make_image_bitmap(information.bitmap.get(), true);
        }
        image->set_image(bitmap_image.get());
    }
    if (prefab == nullptr) {
        for (std::int32_t index = 0; index != VISIBLE_PARAMETER_LIMIT; ++index) {
            panel->set_view_visible(parameter_identifier("param%d.label", index).data(), false);
            panel->set_view_visible(parameter_identifier("param%d.combobox", index).data(), false);
        }
        return;
    }
    fill_parameter_views(panel, prefab, values, label);
}

namespace {
void reselect_parameters(engine::gui::Window* panel, SupportPrefab const* prefab, std::array<double, 3> const& values) {
    auto const parameter_count = prefab->parameter_count;
    if (parameter_count < 1) {
        return;
    }
    auto const shown_count = parameter_count < VISIBLE_PARAMETER_LIMIT ? parameter_count : VISIBLE_PARAMETER_LIMIT;
    select_enumeration(panel, 0, prefab->parameters[0], values[0]);
    if (shown_count == 1) {
        return;
    }
    select_enumeration(panel, 1, prefab->parameters[1], values[1]);
    if (shown_count == 2) {
        return;
    }
    select_enumeration(panel, 2, prefab->parameters[2], values[2]);
}
}

std::uint32_t Editor::selected_support_color(std::uint32_t fallback, std::int32_t color_source) const {
    if (coaster == nullptr) {
        return fallback;
    }
    auto const& style = coaster->style_settings;
    switch (color_source) {
    case 1:
        return style.support_color;
    case 2:
        return style.handrails_color;
    case 3:
        return style.catwalk_color;
    case 4:
        return style.main_color;
    default:
        return fallback;
    }
}

void Editor::update_support_panel() {
    auto* const panel = panel_windows[SUPPORT_PANEL_INDEX].get();
    if (panel == nullptr) {
        return;
    }
    engine::JobState job;
    FlagGuard first_guard(filling_support_panels);
    FlagGuard second_guard(filling_prefab_panel);
    std::string path_text;
    auto dims_tunnel = support_settings.dims_tunnel;
    std::uint32_t color_mode = support_settings.color_mode;
    auto color = static_cast<std::uint32_t>(support_settings.color);
    engine::FilePath prefab_path = support_prefab_path;
    auto parameters = support_parameters;
    char const* message = "None selected";
    auto enabled = true;
    if (coaster != nullptr) {
        auto const pick = coaster->selected_pick_object();
        message = pick.several ? "Multiple supports selected" : "None selected";
        auto const* const support = pick.object;
        if (support != nullptr) {
            SupportRailConnector const* connector = nullptr;
            auto const* const node = support->query_as_node();
            if (node != nullptr) {
                auto const* const rail_node = node->query_as_rail_node();
                if (rail_node != nullptr) {
                    connector = rail_node->owner_rail_connector;
                }
            } else {
                connector = support->query_as_rail_connector();
            }
            enabled = false;
            message = "Other support selected";
            if (connector != nullptr && connector->kind == rail_connector_prefab_kind) {
                dims_tunnel = has_flag(connector->flags, SupportFlag::dims_tunnel);
                prefab_path = connector->path();
                parameters = connector->parameters;
                enabled = true;
                message = "Prefab selected";
            }
            auto const* const colorable = support->query_colorable_component();
            if (colorable != nullptr) {
                auto flags = support->flags;
                color_mode = support_prefab_properties(&flags);
                if (color_mode == 0) {
                    color = static_cast<std::uint32_t>(colorable->color_index);
                }
            }
        }
    }
    panel->set_view_text("message.label", message);
    auto const shown_color = selected_support_color(color, color_mode);
    panel->set_view_enabled("browseprefabfilepath.button", enabled);
    panel->set_view_enabled("prefabfilepath.textfield", enabled);
    prefab_path.get_text(path_text);
    panel->set_view_string("prefabfilepath.textfield", path_text.c_str());
    panel->set_view_integer("colormode.combobox", profile_index(profile_lists.color_sources, profile_lists.color_source_remaps, color_mode));
    panel->set_view_enabled("colormode.combobox", enabled);
    panel->set_view_color("color.colorfield", shown_color);
    panel->set_view_enabled("color.colorfield", enabled && color_mode == 0);
    panel->set_view_boolean("dimtunnel.checkbox", dims_tunnel);
    panel->set_view_enabled("dimtunnel.checkbox", enabled);
    SupportPrefab* prefab = nullptr;
    if (!prefab_path.text.empty() && park != nullptr) {
        prefab = park->support_template_or_prefab(job, prefab_path);
    }
    if (prefab_path.text != shown_support_prefab_path.text) {
        shown_support_prefab_path = prefab_path;
        refresh_prefab_preview(panel, job, prefab_path, prefab, parameters, path_text);
    }
    if (prefab != nullptr) {
        reselect_parameters(panel, prefab, parameters);
    }
}

namespace {
constexpr std::int32_t PARAMETER_COUNT_LIMIT = 3;
}

void Editor::show_support_panel(bool toggles, std::size_t panel_index, bool Editor::* guard, engine::gui::Window* (Editor::*obtain)()) {
    auto* const previous = panel_windows[panel_index].get();
    FlagGuard flag_guard(this->*guard);
    auto* const window = (this->*obtain)();
    auto const shown = window->shown;
    auto const fading = window->fading_out;
    if (toggles && shown && !fading) {
        window->hide();
        return;
    }
    auto const positions = shown ? fading && previous == nullptr : previous == nullptr;
    if (positions) {
        place_panel(window, panel_window_uuid(panel_index), false);
    }
    window->show();
    refresh_menu_pending = true;
    refresh_panels();
}

void Editor::run_track_edit_command(TrackEditCommandType type) {
    if (park == nullptr) {
        return;
    }
    if (coaster == nullptr) {
        return;
    }
    engine::JobState job;
    auto* const park = this->park.get();
    auto command = create_track_edit_command(type, park, park->coaster_index(coaster.get()));
    execute_command(&job, command.get());
}

void Editor::apply_support_settings(PickChangeFlags const* changes, bool changes_rail_connector_type, bool changes_rail_connector_size) {
    if (coaster == nullptr) {
        return;
    }
    if (park == nullptr) {
        return;
    }
    engine::JobState job;
    auto* const park = this->park.get();
    auto const& settings = support_settings;
    if (changes->flags != 0) {
        SupportProperties properties;
        properties.parameters = support_parameters;
        properties.prefab_path.assign(support_prefab_path);
        properties.color = settings.color;
        properties.beam_rotation = engine::radians(settings.beam_rotation_degrees);
        properties.beam_size = settings.beam_size;
        properties.footer_rotation = engine::radians(settings.footer_rotation_degrees);
        properties.footer_height_offset = settings.footer_height_offset;
        properties.start_extension = settings.start_extension;
        properties.end_extension = settings.end_extension;
        properties.beam_offset = settings.beam_offset;
        properties.start_height_offset = settings.start_height_offset;
        properties.end_height_offset = settings.end_height_offset;
        properties.absolute_roll = settings.absolute_roll;
        properties.color_mode = settings.color_mode;
        properties.beam_type = settings.beam_type;
        properties.beam_node_type = settings.beam_node_type;
        properties.beam_lod_priority = settings.beam_lod_priority;
        properties.footer_connection_style = settings.footer_connection_style;
        properties.footer_base_style = settings.footer_base_style;
        properties.dims_tunnel = settings.dims_tunnel;
        properties.no_start_cap = settings.no_start_cap;
        properties.no_end_cap = settings.no_end_cap;
        properties.no_caps_for_lods = settings.no_caps_for_lods;
        properties.display_screws = settings.display_screws;
        auto command = ChangeSupportPropertiesCommand::create(park, park->coaster_index(coaster.get()), &changes->flags, &properties);
        execute_command(&job, command.get());
    }
    if (changes_rail_connector_type || changes_rail_connector_size) {
        engine::IntrusivePointer<NLCommand> const command{new ChangeSupportRailConnectorTypeOrSizeCommand(
            park, park->coaster_index(coaster.get()), changes_rail_connector_type, settings.rail_connector_style, changes_rail_connector_size,
            settings.rail_connector_size)};
        execute_command(&job, command.get());
    }
}

void Editor::clear_generated_supports() {
    run_track_edit_command(TrackEditCommandType::clear_generated_supports);
}

void Editor::atomize_prefabs() {
    run_track_edit_command(TrackEditCommandType::atomize_prefabs);
}

void Editor::beam_nodes_to_free_nodes() {
    run_track_edit_command(TrackEditCommandType::support_beam_nodes_to_free_nodes);
}

engine::gui::Window* Editor::obtain_free_node_panel() {
    if (panel_windows[FREE_NODE_PANEL_INDEX] != nullptr) {
        return panel_windows[FREE_NODE_PANEL_INDEX].get();
    }
    FlagGuard guard(filling_support_panels);
    auto* const callback = create_event_callback(&Editor::handle_free_node_panel_event);
    engine::IntrusivePointer<engine::RefObject> callback_reference(callback);
    {
        engine::FilePath const path("base:data/gui/editor/supports/freenodepanel.xml");
        auto loaded = engine::gui::load_window_file(path, callback, nullptr);
        panel_windows[FREE_NODE_PANEL_INDEX] = std::move(loaded);
    }
    auto* const window = panel_windows[FREE_NODE_PANEL_INDEX].get();
    window->set_focuses_default_view(false);
    window->set_view_text("posxunit.label", current_length_unit_name());
    window->set_view_text("posyunit.label", current_length_unit_name());
    window->set_view_text("poszunit.label", current_length_unit_name());
    color_axis_labels(window, {"pos"});
    return panel_windows[FREE_NODE_PANEL_INDEX].get();
}

engine::gui::Window* Editor::obtain_prefab_panel() {
    if (panel_windows[PREFAB_PANEL_INDEX] != nullptr) {
        return panel_windows[PREFAB_PANEL_INDEX].get();
    }
    FlagGuard guard(filling_support_panels);
    auto* const callback = create_event_callback(&Editor::handle_prefab_panel_event);
    engine::IntrusivePointer<engine::RefObject> callback_reference(callback);
    {
        engine::FilePath const path("base:data/gui/editor/supports/prefabpanel.xml");
        auto loaded = engine::gui::load_window_file(path, callback, nullptr);
        panel_windows[PREFAB_PANEL_INDEX] = std::move(loaded);
    }
    fill_color_source_combo(panel_windows[PREFAB_PANEL_INDEX].get(), "colormode.combobox");
    return panel_windows[PREFAB_PANEL_INDEX].get();
}

void Editor::show_free_node_panel(bool toggles) {
    show_support_panel(toggles, FREE_NODE_PANEL_INDEX, &Editor::filling_free_node_panel, &Editor::obtain_free_node_panel);
}

void Editor::show_prefab_panel(bool toggles) {
    show_support_panel(toggles, PREFAB_PANEL_INDEX, &Editor::filling_prefab_panel, &Editor::obtain_prefab_panel);
}

bool Editor::handle_prefab_panel_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    auto* const editor = this;
    if (input_blocked()) {
        return false;
    }
    auto result = false;
    auto const guarded = editor->filling_prefab_panel;
    auto apply = [&](std::uint32_t changes) {
        PickChangeFlags const flags{changes};
        editor->apply_support_settings(&flags, false, false);
    };
    if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::pressed)) {
        if (source->has_identifier("browseprefabfilepath.button") || source->has_identifier("prefab.image")) {
            result = true;
            if (!guarded) {
                editor->choose_prefab(true);
            }
        }
    } else if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::integer_value_changed)) {
        if (source->has_identifier("colormode.combobox")) {
            result = true;
            if (!guarded) {
                editor->support_settings.color_mode = profile_entry_value(editor->profile_lists.color_sources, data->argument);
                apply(0x8);
                editor->refresh_menu_pending = true;
            }
        } else if (!guarded && editor->panel_windows[PREFAB_PANEL_INDEX] != nullptr) {
            std::array<char, IDENTIFIER_BUFFER_SIZE> identifier;
            for (std::int32_t index = 0; index != PARAMETER_COUNT_LIMIT; ++index) {
                std::snprintf(identifier.data(), identifier.size(), "param%d.combobox", index);
                if (!source->has_identifier(identifier.data())) {
                    continue;
                }
                auto value = data->argument;
                auto combo = editor->panel_windows[PREFAB_PANEL_INDEX]->find_combo_box_view(identifier.data());
                if (combo.get() != nullptr && value >= 0) {
                    auto const* const list = combo->list.get();
                    if (value < static_cast<std::int32_t>(list->items.size())) {
                        auto* const item = list->item(value);
                        if (item != nullptr) {
                            auto* const user_object = item->user_object.get();
                            if (user_object != nullptr) {
                                auto const* const integer = dynamic_cast<IntAsRefObject const*>(user_object);
                                if (integer != nullptr) {
                                    value = integer->value;
                                }
                            }
                        }
                    }
                }
                editor->support_parameters[static_cast<std::size_t>(index)] = static_cast<double>(value);
                auto const flags = support_parameter_change_flags(index);
                editor->apply_support_settings(&flags, false, false);
                editor->refresh_menu_pending = true;
                result = true;
                break;
            }
        }
    } else if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::boolean_value_changed)) {
        if (source->has_identifier("dimtunnel.checkbox")) {
            result = true;
            if (!guarded) {
                editor->support_settings.dims_tunnel = data->argument != 0;
                apply(0x800000);
                editor->refresh_menu_pending = true;
            }
        }
    } else if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::foreground_color_changed)) {
        if (source->has_identifier("color.colorfield")) {
            result = true;
            if (!guarded) {
                editor->support_settings.color = data->argument;
                apply(0x10);
                editor->refresh_menu_pending = true;
            }
        }
    }
    editor->refresh_panels();
    return result;
}

std::uint8_t Editor::profile_entry_value(std::vector<EditorProfileEntry> const& entries, std::int32_t index) {
    auto const count = entries.size();
    if (index >= 0 && static_cast<std::uint64_t>(index) < count) {
        return static_cast<std::uint8_t>(entries[index].type);
    }
    for (auto const& entry : entries) {
        if ((entry.type >> 8) != 0) {
            return static_cast<std::uint8_t>(entry.type);
        }
    }
    return 0;
}

std::int32_t Editor::support_layout_kind(std::vector<EditorProfileOption> const& layouts, std::int32_t index) {
    auto const count = layouts.size();
    if (index >= 0 && static_cast<std::uint64_t>(index) < count) {
        return layouts[index].type;
    }
    for (auto const& layout : layouts) {
        if (layout.fallback) {
            return layout.type;
        }
    }
    return 0;
}

void Editor::set_free_node_position(CoordinateAxis axis, double value) {
    if (coaster == nullptr) {
        return;
    }
    if (park == nullptr) {
        return;
    }
    engine::JobState job;
    auto const converted = unit_system().get()->length_from_unit(value);
    SupportProperties properties;
    std::uint32_t changes;
    if (axis == CoordinateAxis::x) {
        properties.free_node_position.x = static_cast<float>(converted);
        changes = support_property_change::FREE_NODE_X;
    } else if (axis == CoordinateAxis::y) {
        properties.free_node_position.y = static_cast<float>(converted);
        changes = support_property_change::FREE_NODE_Y;
    } else if (axis == CoordinateAxis::z) {
        properties.free_node_position.z = static_cast<float>(converted);
        changes = support_property_change::FREE_NODE_Z;
    } else {
        return;
    }
    auto* const park = this->park.get();
    auto command = ChangeSupportPropertiesCommand::create(park, park->coaster_index(coaster.get()), &changes, &properties);
    execute_command(&job, command.get());
}

bool Editor::handle_free_node_panel_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    auto* const editor = this;
    if (input_blocked()) {
        return false;
    }
    auto result = false;
    if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::numeric_value_changed)) {
        auto axis = CoordinateAxis::none;
        if (source->has_identifier("posx.textfield")) {
            axis = CoordinateAxis::x;
        } else if (source->has_identifier("posy.textfield")) {
            axis = CoordinateAxis::y;
        } else if (source->has_identifier("posz.textfield")) {
            axis = CoordinateAxis::z;
        }
        if (axis != CoordinateAxis::none) {
            result = true;
            if (!editor->filling_free_node_panel && source->is_enabled()) {
                editor->set_free_node_position(axis, engine::gui::object_event_number(data));
                editor->obtain_views()->refresh_views();
                editor->redraw_pending = 1;
            }
        }
    }
    editor->refresh_panels();
    return result;
}

void Editor::choose_prefab(bool from_panel) {
    if (park == nullptr) {
        return;
    }
    engine::JobState job;
    std::vector<engine::FilePath> selected_paths;
    MultiBrowserDialog* dialog = nullptr;
    {
        auto const base = park_file_path();
        dialog = open_support_prefab_browser(true, "Park Base", base, false, true);
    }
    if (from_panel && panel_windows[PREFAB_PANEL_INDEX] != nullptr) {
        engine::FilePath current;
        std::string text;
        if (panel_windows[PREFAB_PANEL_INDEX]->get_view_string("prefabfilepath.textfield", &text)) {
            current.set_text(text.c_str());
            if (!current.text.empty()) {
                selected_paths.push_back(current);
            }
        }
    } else if (!support_prefab_path.text.empty()) {
        selected_paths.push_back(support_prefab_path);
    }
    if (dialog->run(&selected_paths, false) != engine::gui::DialogResult::accepted) {
        return;
    }
    if (selected_paths.empty()) {
        return;
    }
    auto const& chosen = selected_paths.front();
    engine::FilePath relative;
    bool made_relative;
    {
        auto const base = park_file_path();
        made_relative = base.make_relative_checked(chosen, relative, true);
    }
    if (!made_relative) {
        refresh_panels();
        return;
    }
    chosen_support_prefab = park->support_template_or_prefab(job, chosen);
    support_prefab_path.assign(chosen);
    support_parameters[0] = 0;
    auto const first_parameter_changes = support_parameter_change_flags(0).flags;
    support_parameters[1] = 0;
    auto const second_parameter_changes = support_parameter_change_flags(1).flags;
    support_parameters[2] = 0;
    auto const third_parameter_changes = support_parameter_change_flags(2).flags;
    PickChangeFlags const flags{first_parameter_changes | second_parameter_changes | third_parameter_changes | support_property_change::PREFAB_PATH};
    auto const* const prefab = chosen_support_prefab;
    if (prefab != nullptr && prefab->parameter_count >= 1) {
        auto const count = prefab->parameter_count < PARAMETER_COUNT_LIMIT ? prefab->parameter_count : PARAMETER_COUNT_LIMIT;
        support_parameters[0] = prefab->parameters[0].default_value;
        if (count != 1) {
            support_parameters[1] = prefab->parameters[1].default_value;
            if (count != 2) {
                support_parameters[2] = prefab->parameters[2].default_value;
            }
        }
    }
    apply_support_settings(&flags, false, false);
    if (!from_panel) {
        set_tool_mode(EditorToolMode::add_support_prefab);
    }
    refresh_menu_pending = true;
    refresh_panels();
}

void Editor::generate_wooden_supports() {
    if (park == nullptr) {
        return;
    }
    if (coaster == nullptr) {
        return;
    }
    auto* const generator_dialog = new WoodenSupportsGeneratorDialog();
    engine::IntrusivePointer<WoodenSupportsGeneratorDialog> const release_on_exit{generator_dialog};
    coaster->refresh_support_option_flags();
    generator_dialog->options = coaster->supports->options;
    if (generator_dialog->run_modal() != engine::gui::DialogResult::accepted) {
        return;
    }
    coaster->supports->options = generator_dialog->options;
    std::uint32_t const changes = 0x4000;
    coaster->add_changes(changes);
    park->update_changes(nullptr);
    if (generator_dialog->options.build_mode != WoodenSupportBuildMode::generate_final) {
        return;
    }
    generator_dialog->options.build_mode = WoodenSupportBuildMode::disabled;
    coaster->supports->options = generator_dialog->options;
    engine::JobState job;
    auto const coaster_index = park->coaster_index(coaster.get());
    engine::IntrusivePointer<NLCommand> const command{new GenerateFinalWoodenSupportsCommand(park.get(), coaster_index, generator_dialog->options.clear_previous)};
    execute_command(&job, command.get());
}

namespace {
constexpr std::uint32_t free_prefab_kind = 1;
}

void Editor::place_clipboard_template(EditView* edit_view, engine::gui::Point const* point, std::int32_t action, SupportTemplate const* support_template) {
    switch (support_template->type) {
    case SupportTemplateType::free_node: {
        engine::Vector3<float> position;
        if (!pick_support_node_position(edit_view, point, action, nullptr, &position)) {
            return;
        }
        support_template->place_free_node(this, park.get(), coaster.get(), &position, false);
        return;
    }
    case SupportTemplateType::footer: {
        engine::Vector3<float> position;
        if (!pick_footer_position(edit_view, point, action, nullptr, &position)) {
            return;
        }
        support_template->place_footer(this, park.get(), coaster.get(), &position, false);
        return;
    }
    case SupportTemplateType::rail_connector: {
        std::int32_t coaster_index;
        std::int32_t track_index;
        double vertex_span_position;
        if (!pick_support_track_position(edit_view, point, action, nullptr, &coaster_index, &track_index, &vertex_span_position)) {
            return;
        }
        support_template->place_on_track(this, park.get(), coaster.get(), track_index, vertex_span_position, false);
        return;
    }
    default:
        return;
    }
}

void Editor::paste_clipboard(EditView* edit_view, engine::gui::Point const* point, std::int32_t action) {
    bool on_terrain = false;
    std::uint64_t entry_count = 0;
    if (!path_list->query(&on_terrain, &entry_count)) {
        return;
    }
    WaitCursorScope const wait_cursor{engine::gui::is_initialized()};
    engine::JobState job;
    engine::Vector3<float> position;
    engine::IntrusivePointer<SceneObjectInstance> primary_instance;
    if (scenery_add_on_plane) {
        engine::Vector3<float> rotation;
        if (!pick_scenery_surface(edit_view, point, action, nullptr, &position, &rotation)) {
            return;
        }
        auto const single_entry = entry_count == 1;
        primary_instance = path_list->paste(&job, this, park.get(), &position, single_entry ? &rotation : nullptr, single_entry);
    } else if (on_terrain) {
        float distance;
        if (!pick_scenery_terrain_position(edit_view, point, action, nullptr, &position, &distance)) {
            return;
        }
        primary_instance = path_list->paste(&job, this, park.get(), &position, nullptr, false);
    } else {
        if (!pick_scenery_position(edit_view, point, action, nullptr, &position)) {
            return;
        }
        primary_instance = path_list->paste(&job, this, park.get(), &position, nullptr, false);
    }
    if (primary_instance == nullptr) {
        return;
    }
    remember_selected_pick_object(primary_instance.get(), true);
    refresh_panels();
}

void Editor::add_support_prefab_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action, std::uint8_t const*,
                                              std::int32_t click_paste) {
    if (click_paste != 0) {
        auto* const clipboard = path_list.get();
        if (clipboard == nullptr) {
            return;
        }
        auto const* const support_template = clipboard->support_template.get();
        if (support_template != nullptr) {
            place_clipboard_template(edit_view, point, action, support_template);
        }
        paste_clipboard(edit_view, point, action);
        return;
    }
    auto const* const prefab = chosen_support_prefab;
    if (prefab == nullptr) {
        return;
    }
    if (support_prefab_path.text.empty()) {
        return;
    }
    if (prefab->type != SupportTemplateType::rail_connector) {
        return;
    }
    std::int32_t coaster_index;
    std::int32_t track_index;
    double vertex_span_position;
    if (!pick_support_track_position(edit_view, point, action, nullptr, &coaster_index, &track_index, &vertex_span_position)) {
        return;
    }
    auto const& settings = support_settings;
    auto command = AddSupportTrackPointCommand::create(park.get(), coaster_index, track_index, vertex_span_position, 0.0, free_prefab_kind,
                                                         settings.color_mode, static_cast<std::uint32_t>(settings.color), settings.dims_tunnel,
                                                         &support_prefab_path, &support_parameters);
    commit_reference(command.get());
}

namespace {
constexpr std::size_t SETTINGS_PANEL_INDEX = 9;

constexpr std::int32_t prefab_connector_kind = 1;

constexpr std::uint64_t ROTATION_SHAPE_COUNT = 6;

struct SizeLabels {
    char const* first;
    char const* second;
};

constexpr std::array<SizeLabels, 9> SIZE_LABELS = {{
    {"Outer Diameter:", nullptr},
    {"Profile Width:", "Profile Height:"},
    {nullptr, nullptr},
    {"Profile Width:", "Profile Height:"},
    {"Profile Width:", "Profile Height:"},
    {"Profile Width:", "Profile Height:"},
    {"Profile Width:", "Profile Height:"},
    {"Start Width:", "End Width:"},
    {"Outer Diameter:", nullptr},
}};

std::size_t size_label_row(BeamType beam_type) {
    switch (beam_type) {
    case BeamType::l_beam:
        return 3;
    case BeamType::i_beam:
        return 4;
    case BeamType::box_beam:
        return 1;
    case BeamType::wooden_beam:
        return 6;
    case BeamType::wooden_catwalk:
        return 7;
    case BeamType::c_beam:
        return 5;
    case BeamType::steel_cable:
        return 8;
    default:
        return 0;
    }
}

}

void Editor::update_support_settings_panel() {
    auto* const panel = panel_windows[SETTINGS_PANEL_INDEX].get();
    if (panel == nullptr) {
        return;
    }
    FlagGuard first_guard(filling_support_panels);
    FlagGuard second_guard(filling_support_settings_panel);
    auto settings = support_settings;
    auto copy_button = panel->find_button_view("copy.button");
    ASSERT(copy_button.get() != nullptr);
    auto paste_button = panel->find_button_view("paste.button");
    ASSERT(paste_button.get() != nullptr);
    char const* message = "None selected";
    bool beam_enabled = true;
    bool color_enabled = true;
    bool footer_enabled = true;
    bool rail_connector_enabled = true;
    bool beam_node_enabled = true;
    auto const show_unavailable = [&](bool several) {
        copy_button->set_enabled(false);
        copy_button->set_tooltip(std::string());
        copy_button->set_disabled_message("A single support needs to be selected");
        if (several) {
            paste_button->set_enabled(true);
            paste_button->set_text("Apply");
            paste_button->set_tooltip("Assign the displayed settings (default settings) to all selected supports");
            message = "Multiple supports selected";
            return;
        }
        paste_button->set_enabled(false);
        paste_button->set_text("Paste");
        paste_button->set_tooltip(std::string());
        paste_button->set_disabled_message("At least one support needs to be selected");
    };
    auto const show_single = [&](Support const* support) {
        auto const* const beam = support->query_as_beam();
        beam_enabled = beam != nullptr;
        auto beam_node_selected = false;
        auto clears_footer_rotation = true;
        auto rail_connector_fields = false;
        auto beam_node_fields = false;
        footer_enabled = false;
        auto const select_rail_connector = [&](SupportRailConnector const* connector) {
            if (connector->kind == prefab_connector_kind) {
                message = "Prefab selected";
                return;
            }
            settings.rail_connector_style = connector->kind;
            settings.rail_connector_size = connector->size;
            message = "Rail Connector selected";
            rail_connector_fields = true;
        };
        if (beam != nullptr) {
            settings.beam_type = beam->type;
            settings.beam_size = beam->size;
            auto beam_flags = beam->flags;
            auto const absolute_roll = roll_mode_is_absolute(&beam_flags);
            settings.beam_rotation_degrees = static_cast<float>(engine::degrees(beam->roll));
            settings.absolute_roll = absolute_roll;
            settings.start_extension = beam->start_extension;
            settings.end_extension = beam->end_extension;
            settings.beam_offset = beam->offset.x;
            settings.start_height_offset = beam->start_height_offset;
            settings.end_height_offset = beam->end_height_offset;
            auto const flags = beam->flags;
            settings.no_start_cap = has_flag(flags, SupportFlag::open_start_cap);
            settings.no_end_cap = has_flag(flags, SupportFlag::open_end_cap);
            settings.no_caps_for_lods = has_flag(flags, SupportFlag::open_caps_for_lods);
            settings.display_screws = has_flag(flags, SupportFlag::display_bolts);
            settings.beam_lod_priority = static_cast<std::uint8_t>(beam->group());
            message = "Beam selected";
        } else if (auto const* const node = support->query_as_node(); node == nullptr) {
            auto const* const connector = support->query_as_rail_connector();
            if (connector == nullptr) {
                message = "Support selected";
            } else {
                select_rail_connector(connector);
            }
        } else if (auto const* const beam_node = node->query_as_beam_node(); beam_node != nullptr) {
            beam_node_selected = true;
            settings.beam_node_type = beam_node->node_type;
            message = "Beam Node selected";
            beam_node_fields = true;
        } else if (auto const* const footer = node->query_as_footer_node(); footer != nullptr) {
            clears_footer_rotation = false;
            settings.footer_rotation_degrees = static_cast<float>(engine::degrees(footer->rotation));
            settings.footer_height_offset = footer->height_offset;
            settings.footer_connection_style = footer->connection_style;
            settings.footer_base_style = footer->footer_type;
            footer_enabled = true;
            message = "Footer selected";
        } else if (node->query_as_free_node() != nullptr) {
            message = "Free Node selected";
        } else if (auto const* const rail_node = node->query_as_rail_node(); rail_node != nullptr) {
            select_rail_connector(rail_node->owner_rail_connector);
        } else {
            message = "Node selected";
        }
        auto const* const colorable = support->query_colorable_component();
        color_enabled = colorable != nullptr;
        if (colorable == nullptr) {
            settings.dims_tunnel = false;
        } else {
            auto flags = support->flags;
            settings.dims_tunnel = has_flag(flags, SupportFlag::dims_tunnel);
            auto const color_mode = support_prefab_properties(&flags);
            settings.color_mode = static_cast<std::uint8_t>(color_mode);
            if (color_mode == 0) {
                settings.color = colorable->color_index;
            }
        }
        if (!beam_node_selected) {
            settings.beam_node_type = BeamNodeType::standard_node;
        }
        if (clears_footer_rotation) {
            settings.footer_rotation_degrees = 0;
        }
        copy_button->set_enabled(true);
        copy_button->set_tooltip("Copy the settings of the selected support to the default settings");
        paste_button->set_enabled(true);
        paste_button->set_text("Paste");
        paste_button->set_tooltip("Assign the default settings to the selected support. The displayed settings are taken from the selected support, and they may differ from the default settings.");
        rail_connector_enabled = rail_connector_fields;
        beam_node_enabled = beam_node_fields;
    };
    if (coaster == nullptr) {
        support_settings.keeps_beam_size = false;
        show_unavailable(false);
    } else {
        auto const pick = coaster->selected_pick_object();
        if (pick.object != nullptr) {
            show_single(pick.object);
        } else if (pick.several) {
            show_unavailable(true);
        } else {
            support_settings.keeps_beam_size = false;
            show_unavailable(false);
        }
    }
    panel->set_view_text("message.label", message);
    settings.color = static_cast<std::int32_t>(
        selected_support_color(static_cast<std::uint32_t>(settings.color), settings.color_mode));
    auto first_size_visible = false;
    auto second_size_visible = false;
    auto rotation_enabled = true;
    auto const beam_type = settings.beam_type;
    if (beam_type >= BeamType::pipe && beam_type <= BeamType::steel_cable) {
        std::uint64_t shape = 2;
        if (beam_type != BeamType::looping_box_beam) {
            auto const row = size_label_row(beam_type);
            panel->set_view_text("beamsizeparam1label.label", SIZE_LABELS[row].first);
            first_size_visible = true;
            shape = row;
        }
        second_size_visible = shape != 0 && shape != 2 && shape != 8 && shape != 9;
        if (second_size_visible) {
            panel->set_view_text("beamsizeparam2label.label", SIZE_LABELS[shape].second);
        }
        rotation_enabled = shape - 1 < ROTATION_SHAPE_COUNT;
        if (!rotation_enabled) {
            settings.beam_rotation_degrees = 0;
            settings.absolute_roll = false;
        }
    }
    auto const beam_type_index =
        snap_beam_profile(beam_type, settings.beam_size.x, settings.beam_size.y,
                          support_settings.keeps_beam_size, &settings.beam_size);
    auto const absolute_roll = settings.absolute_roll;
    panel->set_view_integer("beamtype.combobox", beam_type_index);
    panel->set_view_enabled("beamtype.combobox", beam_enabled);
    panel->set_view_integer("beamrotationmode.radiogroup", absolute_roll);
    auto const rotation_fields_enabled = beam_enabled && rotation_enabled;
    panel->set_view_enabled("beamrotationmode.radiogroup", rotation_fields_enabled);
    panel->set_view_numeric("beamrotation.textfield", static_cast<double>(settings.beam_rotation_degrees));
    panel->set_view_enabled("beamrotation.textfield", rotation_fields_enabled);
    panel->set_view_integer("beamlodpriority.combobox", settings.beam_lod_priority);
    panel->set_view_enabled("beamlodpriority.combobox", beam_enabled);
    panel->set_view_visible("beamrot1.label", rotation_enabled);
    panel->set_view_visible("beamrot2.label", rotation_enabled);
    panel->set_view_visible("beamrot3.label", rotation_enabled);
    panel->set_view_visible("beamrotationmode.radiogroup", rotation_enabled);
    panel->set_view_visible("beamrotation.textfield", rotation_enabled);
    panel->set_view_numeric("beamsizeparam1.textfield", current_length_to_unit(static_cast<double>(settings.beam_size.x)));
    panel->set_view_enabled("beamsizeparam1.textfield", beam_enabled);
    panel->set_view_numeric("beamsizeparam2.textfield", current_length_to_unit(static_cast<double>(settings.beam_size.y)));
    panel->set_view_enabled("beamsizeparam2.textfield", beam_enabled);
    panel->set_view_numeric("beamextralen1.textfield", current_length_to_unit(static_cast<double>(settings.start_extension)));
    panel->set_view_enabled("beamextralen1.textfield", beam_enabled);
    panel->set_view_numeric("beamextralen2.textfield", current_length_to_unit(static_cast<double>(settings.end_extension)));
    panel->set_view_enabled("beamextralen2.textfield", beam_enabled);
    panel->set_view_numeric("beamoffset1.textfield", current_length_to_unit(static_cast<double>(settings.beam_offset)));
    panel->set_view_enabled("beamoffset1.textfield", beam_enabled);
    panel->set_view_numeric("beamoffset2.textfield", current_length_to_unit(static_cast<double>(settings.start_height_offset)));
    panel->set_view_enabled("beamoffset2.textfield", beam_enabled);
    panel->set_view_numeric("beamoffset3.textfield", current_length_to_unit(static_cast<double>(settings.end_height_offset)));
    panel->set_view_enabled("beamoffset3.textfield", beam_enabled);
    panel->set_view_integer("colormode.combobox",
                            profile_index(profile_lists.color_sources, profile_lists.color_source_remaps, settings.color_mode));
    panel->set_view_enabled("colormode.combobox", color_enabled);
    panel->set_view_color("color.colorfield", static_cast<std::uint32_t>(settings.color));
    panel->set_view_enabled("color.colorfield", color_enabled && settings.color_mode == 0);
    panel->set_view_boolean("dimtunnel.checkbox", settings.dims_tunnel);
    panel->set_view_enabled("dimtunnel.checkbox", color_enabled);
    panel->set_view_integer("beamnodetype.combobox",
                            profile_index(profile_lists.beam_node_types, profile_lists.beam_node_type_remaps, static_cast<std::uint32_t>(settings.beam_node_type)));
    panel->set_view_enabled("beamnodetype.combobox", beam_node_enabled);
    panel->set_view_boolean("nostartcap.checkbox", settings.no_start_cap);
    panel->set_view_enabled("nostartcap.checkbox", beam_enabled);
    panel->set_view_boolean("noendcap.checkbox", settings.no_end_cap);
    panel->set_view_enabled("noendcap.checkbox", beam_enabled);
    panel->set_view_boolean("nocapsforlods.checkbox", settings.no_caps_for_lods);
    panel->set_view_enabled("nocapsforlods.checkbox", beam_enabled);
    panel->set_view_boolean("displayscrews.checkbox", settings.display_screws);
    panel->set_view_enabled("displayscrews.checkbox", beam_enabled);
    panel->set_view_numeric("rotation.textfield", static_cast<double>(settings.footer_rotation_degrees));
    panel->set_view_enabled("rotation.textfield", footer_enabled);
    panel->set_view_numeric("footerheight.textfield", current_length_to_unit(static_cast<double>(settings.footer_height_offset)));
    panel->set_view_enabled("footerheight.textfield", footer_enabled);
    panel->set_view_integer("railconnectorstyle.combobox",
                            support_layout_index(profile_lists.support_layouts, profile_lists.support_layout_remaps, settings.rail_connector_style));
    panel->set_view_enabled("railconnectorstyle.combobox", rail_connector_enabled);
    auto const size_option_index = RailConnectorSizeOptions::option_index(settings.rail_connector_style, settings.rail_connector_size,
                                                                           support_settings.custom_rail_connector_size, &settings.rail_connector_size);
    panel->set_view_numeric("railconnectorsize.textfield", current_length_to_unit(settings.rail_connector_size));
    panel->set_view_enabled("railconnectorsize.textfield",
                            rail_connector_enabled ? support_settings.rail_connector_size_editable : false);
    panel->set_view_integer("railconnectorsize.combobox", size_option_index);
    panel->set_view_enabled("railconnectorsize.combobox", rail_connector_enabled);
    panel->set_view_integer("footerconnectionstyle.combobox",
                            profile_index(profile_lists.beam_styles, profile_lists.beam_style_remaps,
                                              static_cast<std::uint32_t>(settings.footer_connection_style)));
    panel->set_view_enabled("footerconnectionstyle.combobox", footer_enabled);
    panel->set_view_integer("footerbasestyle.combobox",
                            profile_index(profile_lists.beam_profiles, profile_lists.beam_profile_remaps,
                                              static_cast<std::uint32_t>(settings.footer_base_style)));
    panel->set_view_enabled("footerbasestyle.combobox", footer_enabled);
    panel->set_view_visible("beamsizeparam1label.label", first_size_visible);
    panel->set_view_visible("beamsizeparam2label.label", second_size_visible);
    panel->set_view_visible("beamsizeparam1.textfield", first_size_visible);
    panel->set_view_visible("beamsizeparam2.textfield", second_size_visible);
    panel->set_view_visible("beamsizeparam1unit.label", first_size_visible);
    panel->set_view_visible("beamsizeparam2unit.label", second_size_visible);
}

void Editor::copy_support_settings() {
    if (coaster == nullptr) {
        return;
    }
    auto const pick = coaster->selected_pick_object();
    if (pick.object == nullptr) {
        return;
    }
    auto const* const support = pick.object;
    auto& settings = support_settings;
    auto const finish = [&] {
        auto const* const colorable = support->query_colorable_component();
        if (colorable != nullptr) {
            settings.dims_tunnel = has_flag(support->flags, SupportFlag::dims_tunnel);
            auto temporary_flags = support->flags;
            settings.color_mode = static_cast<std::uint8_t>(support_prefab_properties(&temporary_flags));
            if (settings.color_mode == 0) {
                settings.color = colorable->color_index;
            }
        }
        update_support_settings_panel();
    };
    auto const copy_rail_connector = [&](SupportRailConnector const* connector) {
        if (connector->kind == prefab_connector_kind) {
            return;
        }
        settings.rail_connector_style = connector->kind;
        settings.rail_connector_size = connector->size;
    };
    if (auto const* const beam = support->query_as_beam(); beam != nullptr) {
        settings.beam_type = beam->type;
        settings.beam_size = beam->size;
        auto beam_flags = beam->flags;
        settings.absolute_roll = roll_mode_is_absolute(&beam_flags);
        settings.beam_rotation_degrees = static_cast<float>(static_cast<double>(beam->roll) * RADIANS_TO_DEGREES);
        settings.start_extension = beam->start_extension;
        settings.end_extension = beam->end_extension;
        settings.beam_offset = beam->offset.x;
        settings.start_height_offset = beam->start_height_offset;
        settings.end_height_offset = beam->end_height_offset;
        auto const flags = beam->flags;
        settings.no_start_cap = has_flag(flags, SupportFlag::open_start_cap);
        settings.no_end_cap = has_flag(flags, SupportFlag::open_end_cap);
        settings.no_caps_for_lods = has_flag(flags, SupportFlag::open_caps_for_lods);
        settings.display_screws = has_flag(flags, SupportFlag::display_bolts);
        settings.beam_lod_priority = static_cast<std::uint8_t>(beam->group());
        finish();
        return;
    }
    auto const* const node = support->query_as_node();
    if (node == nullptr) {
        if (auto const* const connector = support->query_as_rail_connector(); connector != nullptr) {
            copy_rail_connector(connector);
        }
        finish();
        return;
    }
    if (auto const* const beam_node = node->query_as_beam_node(); beam_node != nullptr) {
        settings.beam_node_type = beam_node->node_type;
        finish();
        return;
    }
    if (auto const* const footer = node->query_as_footer_node(); footer != nullptr) {
        settings.footer_rotation_degrees = static_cast<float>(static_cast<double>(footer->rotation) * RADIANS_TO_DEGREES);
        settings.footer_height_offset = footer->height_offset;
        settings.footer_connection_style = footer->connection_style;
        settings.footer_base_style = footer->footer_type;
        finish();
        return;
    }
    if (node->query_as_free_node() == nullptr) {
        if (auto const* const rail_node = node->query_as_rail_node(); rail_node != nullptr) {
            copy_rail_connector(rail_node->owner_rail_connector);
        }
    }
    finish();
}

void Editor::update_rail_connector_size_combo() {
    auto* const panel = panel_windows[SETTINGS_PANEL_INDEX].get();
    if (panel == nullptr) {
        return;
    }
    std::int32_t style_index = 0;
    auto const found = panel->get_view_integer("railconnectorstyle.combobox", &style_index);
    if (!found || style_index == -1) {
        return;
    }
    auto const& layouts = profile_lists.support_layouts;
    std::int32_t kind = 0;
    if (style_index >= 0 && static_cast<std::uint64_t>(style_index) < layouts.size()) {
        kind = layouts[style_index].type;
    } else {
        for (auto const& layout : layouts) {
            if (layout.fallback) {
                kind = layout.type;
                break;
            }
        }
    }
    RailConnectorSizeOptions options;
    options.build_rail_connector_size_options(static_cast<std::uint32_t>(kind));
    auto combo = panel->find_combo_box_view("railconnectorsize.combobox");
    if (combo.get() != nullptr) {
        combo->clear_items(false);
        support_settings.rail_connector_size_editable = false;
        for (std::size_t index = 0; index != options.options.size(); ++index) {
            auto const& option = options.options[index];
            combo->add_item(option.name.c_str(), false);
            if (option.custom_size) {
                support_settings.rail_connector_size_editable = true;
            }
        }
        combo->refresh_items();
    }
    panel->set_view_enabled("railconnectorsize.textfield", support_settings.rail_connector_size_editable);
}

void Editor::import_supports() {
    ChosenFiles chosen;
    auto* const park = this->park.get();
    ASSERT(park != nullptr);
    auto* const coaster = this->coaster.get();
    ASSERT(coaster != nullptr);
    auto* const supports = coaster->supports.get();
    ASSERT(supports != nullptr);
    engine::gui::FileDialogFlag const flags{};
    auto accepted = false;
    {
        engine::FilePath default_path;
        accepted = choose_existing_files("Import Supports from XML File", ".xml", "41fb4636-f538-43f9-abea-2b4475a27508", &default_path, "XML file (*.xml)|*.xml||", &chosen.files, nullptr, &flags);
    }
    if (!accepted) {
        return;
    }
    engine::JobState job;
    engine::XMLDocumentScope document_scope;
    auto& document = document_scope.document;
    auto const* const path = chosen.files.data();
    auto error = document.load_path(*path);
    if (error != nullptr) {
        job.add_load_error(error);
        return;
    }
    auto* const root = document.root.get();
    if (root == nullptr || root->name != "root") {
        job.add_path_error_formatted(*path, "no <root> tag found");
        return;
    }
    auto* const supports_tag = root->find_tag_element("supports");
    if (supports_tag == nullptr) {
        job.add_path_error_formatted(*path, "no <supports> tag found");
        return;
    }
    WaitCursorScope const wait_cursor(engine::gui::is_initialized());
    begin_command_group(&job);
    SupportsImportState state;
    state.job = &job;
    state.park = park;
    state.coaster = coaster;
    state.editor = this;
    state.supports = supports;
    state.coaster_index = park->coaster_index(coaster);
    state.import_support_tags(supports_tag, 0);
    for (auto* const node : state.temporary_nodes) {
        auto const handle = supports->to_handle(node);
        if (handle.type != SupportHandleType::free_node) {
            continue;
        }
        engine::IntrusivePointer<NLCommand> const command{new DeleteFreeNodeCommand(park, state.coaster_index, handle.index)};
        execute_command(&job, command.get());
    }
    end_command_group(&job, "Import Supports");
}

void Editor::show_side_window(engine::gui::Window* (Editor::*obtain_window)(), EditorSideWindowKind kind) {
    finish_construction();
    auto* const side_window = (this->*obtain_window)();
    active_side_window = side_window;
    side_window->show();
    side_window_kind = kind;
    layout_windows();
    obtain_views()->refresh_views();
    refresh_menu_pending = true;
    redraw_pending = 1;
    refresh_panels();
}

void Editor::show_changed_side_window(engine::gui::Window* (Editor::*obtain_window)(), EditorSideWindowKind kind) {
    if (side_window_kind == kind) {
        return;
    }
    show_side_window(obtain_window, kind);
}

void Editor::show_park_tab() {
    show_side_window(&Editor::create_park_side_window, EditorSideWindowKind::park);
}

void Editor::show_coaster_tab() {
    show_changed_side_window(&Editor::create_coaster_side_window, EditorSideWindowKind::coaster);
}

void Editor::show_track_tab() {
    show_changed_side_window(&Editor::create_track_side_window, EditorSideWindowKind::track);
}

void Editor::show_element_tab() {
    show_changed_side_window(&Editor::create_element_side_window, EditorSideWindowKind::element);
}

void Editor::show_supports_tab() {
    show_changed_side_window(&Editor::create_supports_side_window, EditorSideWindowKind::supports);
}

void Editor::show_terrain_tab() {
    show_changed_side_window(&Editor::create_terrain_side_window, EditorSideWindowKind::terrain);
}

void Editor::show_scenery_tab() {
    show_changed_side_window(&Editor::create_scenery_side_window, EditorSideWindowKind::scenery);
}

void Editor::show_paths_tab() {
    show_side_window(&Editor::create_paths_side_window, EditorSideWindowKind::paths);
}

namespace {
constexpr std::size_t GENERATE_DIALOG_SLOT = 0;

constexpr std::size_t SET_HEIGHT_DIALOG_SLOT = 1;

bool confirm_whole_terrain(std::int32_t first_selected, char const* question) {
    if (first_selected != -1) {
        return true;
    }
    auto const buttons = engine::gui::MessageDialogFlag::yes_no | engine::gui::MessageDialogFlag::question_icon;
    return engine::gui::MessageDialog::show_modal(application_name, question, &buttons) == engine::gui::DialogResult::answered_yes;
}
}

void Editor::terrain_settings() {
    if (park == nullptr) {
        return;
    }
    auto const command = TerrainSettingsCommand::create(park.get());
    if (command == nullptr) {
        return;
    }
    engine::JobState job;
    execute_command(&job, command.get());
}

void Editor::terrain_generate() {
    if (park == nullptr) {
        return;
    }
    auto* const terrain = park->terrain.get();
    if (terrain == nullptr) {
        return;
    }
    auto* window = terrain_dialogs[GENERATE_DIALOG_SLOT].get();
    if (window == nullptr) {
        auto* const created = new GenerateTerrainDialog();
        engine::IntrusivePointer<engine::gui::Window> loaded{created};
        terrain_dialogs[GENERATE_DIALOG_SLOT] = std::move(loaded);
        window = terrain_dialogs[GENERATE_DIALOG_SLOT].get();
    }
    auto* dialog = static_cast<GenerateTerrainDialog*>(window);
    if (dialog->park != park) {
        dialog->park = park;
        dialog = static_cast<GenerateTerrainDialog*>(terrain_dialogs[GENERATE_DIALOG_SLOT].get());
    }
    if (dialog->run_modal() == engine::gui::DialogResult::accepted) {
        dialog = static_cast<GenerateTerrainDialog*>(terrain_dialogs[GENERATE_DIALOG_SLOT].get());
        if (!dialog->heights.empty() && dialog->width >= terrain->vertex_count_x && dialog->depth >= terrain->vertex_count_z) {
            auto command = engine::IntrusivePointer<NLCommand>{new TerrainGenerateCommand(park.get(), dialog->heights.data(), dialog->width, dialog->depth)};
            commit_reference(command.get());
            dialog = static_cast<GenerateTerrainDialog*>(terrain_dialogs[GENERATE_DIALOG_SLOT].get());
        }
        dialog->release_heights();
    }
    dialog = static_cast<GenerateTerrainDialog*>(terrain_dialogs[GENERATE_DIALOG_SLOT].get());
    dialog->park.reset();
}

void Editor::terrain_set_height() {
    if (park == nullptr || park->terrain == nullptr) {
        return;
    }
    auto const first_selected = park->terrain->first_selected_vertex();
    if (!confirm_whole_terrain(first_selected, "Set height to whole terrain?")) {
        return;
    }
    auto* window = terrain_dialogs[SET_HEIGHT_DIALOG_SLOT].get();
    if (window == nullptr) {
        auto* const created = new SetTerrainHeightDialog();
        engine::IntrusivePointer<engine::gui::Window> loaded{created};
        terrain_dialogs[SET_HEIGHT_DIALOG_SLOT] = std::move(loaded);
        window = terrain_dialogs[SET_HEIGHT_DIALOG_SLOT].get();
    }
    auto* const dialog = static_cast<SetTerrainHeightDialog*>(window);
    if (dialog->run_modal() != engine::gui::DialogResult::accepted) {
        return;
    }
    auto command = engine::IntrusivePointer<NLCommand>{new TerrainSetHeightCommand(
        park.get(), first_selected == -1, static_cast<SetTerrainHeightDialog*>(terrain_dialogs[SET_HEIGHT_DIALOG_SLOT].get())->height)};
    commit_reference(command.get());
}

void Editor::terrain_smooth() {
    if (park == nullptr || park->terrain == nullptr) {
        return;
    }
    auto const first_selected = park->terrain->first_selected_vertex();
    if (!confirm_whole_terrain(first_selected, "Apply smoothing to whole terrain?")) {
        return;
    }
    auto command = engine::IntrusivePointer<NLCommand>{new SmoothTerrainCommand(park.get(), first_selected == -1, terrain_influence_size)};
    commit_reference(command.get());
}

void Editor::terrain_flatten() {
    if (park == nullptr || park->terrain == nullptr) {
        return;
    }
    auto const first_selected = park->terrain->first_selected_vertex();
    if (!confirm_whole_terrain(first_selected, "Apply flattening to whole terrain?")) {
        return;
    }
    auto command = engine::IntrusivePointer<NLCommand>{new FlattenTerrainCommand(park.get(), first_selected == -1)};
    commit_reference(command.get());
}

void Editor::terrain_autopaint() {
    if (park == nullptr || park->terrain == nullptr) {
        return;
    }
    auto* const terrain = park->terrain.get();
    auto const first_selected = terrain->first_selected_vertex();
    if (!confirm_whole_terrain(first_selected, "Apply autopaint to whole terrain?")) {
        return;
    }
    auto manually_painted = false;
    for (auto index = terrain->next_manually_painted_vertex(-1); index != -1; index = terrain->next_manually_painted_vertex(index)) {
        TerrainGridIndex const grid_index = {.x = index / terrain->vertex_count_z, .z = index % terrain->vertex_count_z};
        manually_painted = manually_painted || first_selected == -1 || terrain->is_vertex_selected(&grid_index);
    }
    auto clear_manual_layers = false;
    if (manually_painted) {
        auto const buttons = engine::gui::MessageDialogFlag::yes_no | engine::gui::MessageDialogFlag::question_icon;
        clear_manual_layers = engine::gui::MessageDialog::show_modal(application_name, "The selection has manually painted areas. Should these be erased?",
                                                                     &buttons) == engine::gui::DialogResult::answered_yes;
    }
    auto command = engine::IntrusivePointer<NLCommand>{
        new TerrainAutopaintCommand(park.get(), first_selected == -1, clear_manual_layers, terrain_influence_size)};
    commit_reference(command.get());
}

namespace {
constexpr auto MESSAGE_BUTTONS = engine::gui::MessageDialogFlag::ok | engine::gui::MessageDialogFlag::info_icon;

constexpr auto LOWER_HEIGHT_LIMIT = -50.0f;

std::vector<engine::GameObject*> collect_scene_nodes(engine::GameObject* root) {
    std::vector<engine::GameObject*> nodes{root};
    auto limit = nodes.size();
    while (limit != 0) {
        auto pushed = false;
        for (std::size_t index = 0; index != limit; ++index) {
            auto* const current = nodes[index];
            if (has_flag(current->flags, engine::GameObjectFlag::visible_children)) {
                continue;
            }
            for (auto* child = current->first_child.get(); child != nullptr; child = child->next_sibling.get()) {
                if (std::find(nodes.begin(), nodes.end(), child) != nodes.end()) {
                    continue;
                }
                nodes.push_back(child);
                pushed = true;
            }
        }
        limit = nodes.size();
        if (!pushed) {
            break;
        }
    }
    return nodes;
}
}

void Editor::terrain_from_scenery() {
    auto* const park = this->park.get();
    if (park == nullptr) {
        engine::log_error("Park needs to be opened\n");
        return;
    }
    auto* const selected = park->single_selected_scene_object_instance(nullptr);
    if (selected == nullptr) {
        engine::log_error("A single scene objects needs to be selected\n");
        return;
    }
    engine::IntrusivePointer<TerrainFromSceneryDialog> const raw_dialog(new TerrainFromSceneryDialog());
    if (raw_dialog->run_modal() != engine::gui::DialogResult::accepted) {
        return;
    }
    auto const scan_direction = raw_dialog->scan_direction;
    auto const upward = static_cast<TerrainScanDirection>(scan_direction) == TerrainScanDirection::object_bottom;
    auto const ray_height = upward ? 1.0f : -1.0f;
    auto const origin_height = upward ? -51.0f : 501.0f;
    engine::Vector3<float> const direction{.x = 0.0f, .y = ray_height, .z = 0.0f};
    engine::GameObject* node = nullptr;
    if (selected->has_moving_object != 0) {
        node = selected->game_object.get();
    }
    if (node == nullptr) {
        if (!has_flag(selected->flags, SceneObjectInstanceFlag::scene_entity)) {
            return;
        }
        node = selected->game_object.get();
        if (node == nullptr) {
            return;
        }
    }
    auto const nodes = collect_scene_nodes(node);
    auto* const terrain = this->park->terrain.get();
    if (terrain == nullptr) {
        return;
    }
    std::vector<TerrainHeightEntry> entries;
    auto const count_x = terrain->vertex_count_x;
    auto const count_z = terrain->vertex_count_z;
    if (!(count_x >= 1 && count_z >= 1)) {
        auto const buttons = MESSAGE_BUTTONS;
        engine::gui::MessageDialog::show_modal("Terrain from Scenery", "Cannot ray cast scenery object", &buttons);
        return;
    }
    for (std::int32_t x = 0; x != count_x; ++x) {
        for (std::int32_t z = 0; z != count_z; ++z) {
            engine::Vertex vertex;
            terrain->terrain_vertex(x, z, vertex, true);
            engine::Ray const vertical_ray = {.origin = {.x = vertex.position.x, .y = origin_height, .z = vertex.position.z}, .direction = direction};
            engine::RayIntersection ray(std::numeric_limits<float>::max());
            ray.layer_mask = UINT32_MAX;
            ray.distance = 552.0f;
            auto found = false;
            auto best = 0.0f;
            for (auto* const object : nodes) {
                auto candidate = best;
                if (object->intersect_ray(&ray, &vertical_ray)) {
                    auto const hit_height = ray.hit_position.y;
                    auto const limited = std::fmin(hit_height, 500.0f);
                    candidate = hit_height > LOWER_HEIGHT_LIMIT ? limited : LOWER_HEIGHT_LIMIT;
                    if (found) {
                        if (upward) {
                            candidate = candidate < best ? candidate : best;
                        } else {
                            candidate = best < candidate ? candidate : best;
                        }
                    }
                    found = true;
                }
                best = candidate;
            }
            if (found) {
                entries.push_back({.x = x, .z = z, .height = best});
            }
        }
    }
    if (entries.empty()) {
        auto const buttons = MESSAGE_BUTTONS;
        engine::gui::MessageDialog::show_modal("Terrain from Scenery", "Cannot ray cast scenery object", &buttons);
        return;
    }
    auto command = engine::IntrusivePointer<NLCommand>{new TerrainImportCommand(this->park.get(), entries)};
    commit_reference(command.get());
}

void Editor::refresh_edit_views() {
    obtain_views()->refresh_views();
}

namespace {
constexpr std::int32_t prefab_kind = 1;

constexpr std::uint64_t SPECIAL_TRACK_PROPERTY_LIMIT = static_cast<std::uint64_t>(-3);
}

void Editor::show_picked_support_panel(Support* support) {
    auto* const connector = support->query_as_rail_connector();
    if (connector != nullptr && connector->kind == prefab_kind) {
        show_prefab_panel(false);
        return;
    }
    auto* const node = support->query_as_node();
    if (node == nullptr || node->query_as_free_node() == nullptr) {
        show_support_settings_panel(false);
        return;
    }
    show_free_node_panel(false);
}

bool Editor::view_tool_double_click(EditView* edit_view, engine::gui::Point const* point, bool second_button, bool shift_pressed) {
    remember_edit_view(edit_view);
    std::int64_t index;
    double distance;
    engine::Vector3<float> hit_position;
    auto const pick = pick_object_under_cursor(edit_view, point, &index, &distance, &hit_position);
    if (pick.get() == nullptr) {
        return false;
    }
    Support* picked_support = nullptr;
    auto const* const picked = static_cast<void const*>(pick.get());
    if (park != nullptr) {
        auto* const instance = park->single_selected_scene_object_instance(nullptr);
        if (picked == static_cast<void const*>(instance)) {
            show_instance_panel();
            return true;
        }
    }
    if (coaster == nullptr) {
        return false;
    }
    if (picked == static_cast<void const*>(coaster->selected_vertex(nullptr))) {
        if (shift_pressed) {
            show_rollpoint_panel(false);
            return true;
        }
        show_vertex_panel(false);
        return true;
    }
    if (picked == static_cast<void const*>(coaster->selected_roll_point(nullptr))) {
        show_rollpoint_panel(false);
        return true;
    }
    if (picked == static_cast<void const*>(coaster->selected_four_dimensional_parameter_point(nullptr))) {
        show_parameter_panel(false);
        return true;
    }
    if (picked == static_cast<void const*>(coaster->selected_track_trigger_point(nullptr))) {
        show_trigger_panel(false);
        return true;
    }
    if (coaster->segment_pick_selected(pick.get(), index)) {
        if (second_button || shift_pressed) {
            segment_settings();
            return true;
        }
        section_settings();
        return true;
    }
    if (pick->selected_support_at(index, &picked_support)) {
        show_picked_support_panel(picked_support);
        return true;
    }
    auto* const special_track = coaster->selected_special_track(nullptr);
    if (special_track == nullptr) {
        return false;
    }
    if (picked != static_cast<void const*>(special_track->pick_object.get())) {
        return false;
    }
    if (static_cast<std::uint64_t>(index) - 0x11 > SPECIAL_TRACK_PROPERTY_LIMIT) {
        return false;
    }
    special_track_properties();
    return true;
}

namespace {
constexpr std::size_t TOOL_CAPACITY = 0x1b;

struct ToolIndices {
    std::vector<EditorToolMode> tools;
};
}

void Editor::add_tool_menu_item(engine::IntrusivePointer<engine::gui::MenuItemMenu>* menu, EditorToolMode tool, std::vector<EditorToolMode>* tools) {
    auto const names = tool_names(tool);
    if (names.name == nullptr) {
        return;
    }
    if (names.name[0] == 0 || names.text == nullptr) {
        return;
    }
    if (names.text[0] == 0) {
        return;
    }
    auto item = engine::gui::create_empty_menu_item();
    item->as_gui_object()->set_identifier(names.name);
    item->set_text(names.text);
    auto enabled = false;
    auto* const toolbar = obtain_toolbar();
    if (toolbar != nullptr) {
        auto found = toolbar->find_object(names.name);
        if (found.get() != nullptr) {
            auto* const toolbar_item = dynamic_cast<engine::gui::MenuItem*>(found.get());
            if (toolbar_item != nullptr) {
                enabled = toolbar_item->enabled;
            }
        }
    }
    item->enabled = enabled;
    item->checked = tool_mode == tool;
    auto const added = menu->get()->add_item(item.get());
    auto const slot = static_cast<std::int64_t>(static_cast<std::int32_t>(added.index));
    auto const required = static_cast<std::uint64_t>(slot + 1);
    if (required > tools->size()) {
        tools->resize(required, EditorToolMode::none);
    }
    (*tools)[slot] = tool;
}

void Editor::open_tool_menu() {
    auto menu = engine::gui::create_menu_item_menu();
    ToolIndices indices;
    indices.tools.reserve(TOOL_CAPACITY);
    for (auto const tool : editor_tool_modes) {
        add_tool_menu_item(&menu, tool, &indices.tools);
    }
    apply_menu_icons(&menu);
    menu->set_default_item(static_cast<std::uint32_t>(menu->checked_index()));
    engine::gui::PopUpMenu pop_up(menu.get(), nullptr, {.focused = true});
    auto const selected = pop_up.show(0, nullptr);
    if (selected >= 0 && static_cast<std::uint64_t>(selected) < indices.tools.size()) {
        auto const tool = indices.tools[selected];
        if (tool != EditorToolMode::none) {
            set_tool_mode(tool);
        }
    }
    refresh_panels();
}

namespace {
using SideWindowBuilder = engine::gui::Window* (Editor::*)();

SideWindowBuilder side_window_builder(EditorSideWindowKind kind) {
    switch (kind) {
    case EditorSideWindowKind::park:
        return &Editor::create_park_side_window;
    case EditorSideWindowKind::coaster:
        return &Editor::create_coaster_side_window;
    case EditorSideWindowKind::track:
        return &Editor::create_track_side_window;
    case EditorSideWindowKind::element:
        return &Editor::create_element_side_window;
    case EditorSideWindowKind::supports:
        return &Editor::create_supports_side_window;
    case EditorSideWindowKind::terrain:
        return &Editor::create_terrain_side_window;
    case EditorSideWindowKind::scenery:
        return &Editor::create_scenery_side_window;
    case EditorSideWindowKind::scripting:
        return &Editor::create_scripting_side_window;
    case EditorSideWindowKind::paths:
        return &Editor::create_paths_side_window;
    case EditorSideWindowKind::import_export:
        return &Editor::create_import_export_side_window;
    default:
        return nullptr;
    }
}
}

void Editor::set_tool_mode(EditorToolMode mode) {
    if (tool_mode == mode) {
        return;
    }
    tool_drag_active = false;
    auto changed = pending_commands[0] != nullptr;
    if (changed) {
        static_cast<ModifySelectedPickObjectsCommand*>(pending_commands[0].get())->store_redo_mementos();
        commit_reference(pending_commands[0].get());
        pending_commands[0].reset();
    }
    if (pending_commands[1] != nullptr) {
        static_cast<ExtendedModifyParkCommand*>(pending_commands[1].get())->stop_modifying();
        commit_reference(pending_commands[1].get());
        pending_commands[1].reset();
        changed = true;
    }
    if (pending_commands[4] != nullptr) {
        commit_reference(pending_commands[4].get());
        pending_commands[4].reset();
        changed = true;
    }
    if (pending_commands[3] != nullptr) {
        commit_reference(pending_commands[3].get());
        pending_commands[3].reset();
        changed = true;
    }
    if (pending_commands[2] != nullptr) {
        static_cast<ExtendedModifyParkCommand*>(pending_commands[2].get())->stop_modifying();
        commit_reference(pending_commands[2].get());
        pending_commands[2].reset();
        changed = true;
    }
    if (changed) {
        mark_all_panels_changed();
        obtain_views()->refresh_views();
        redraw_pending = 1;
    }
    auto const previous_mode = tool_mode;
    switch (previous_mode) {
    case EditorToolMode::select_modify:
        if (mode != EditorToolMode::rotate && mode != EditorToolMode::element_editing) {
            if (auto* const park = this->park.get(); park != nullptr) {
                park->reset_edit_session();
                selected_pick_object.reset();
                selected_pick_index = -1;
            }
            mark_all_panels_changed();
        }
        break;
    case EditorToolMode::start_vertex:
    case EditorToolMode::add_vertex:
    case EditorToolMode::insert_vertex:
        if (hover_edit_object != nullptr) {
            vertex_tool_vertex_index = -1;
            vertex_tool_track_index = -1;
            vertex_tool_special_track_hovered = false;
            vertex_preview_shown = false;
            hover_edit_object->release_draw_objects(false);
        }
        break;
    case EditorToolMode::add_beam:
        beam_start_handle.reset();
        break;
    case EditorToolMode::element_editing: {
        engine::gui::Window* window = nullptr;
        if (edit_windows[0] != nullptr && edit_windows[0]->shown && !edit_windows[0]->fading_out) {
            window = edit_windows[0].get();
        } else if (edit_windows[1] != nullptr && edit_windows[1]->shown && !edit_windows[1]->fading_out) {
            window = edit_windows[1].get();
        }
        if (window != nullptr) {
            tool_mode = mode;
            window->fire_activated_event(true);
        }
        break;
    }
    case EditorToolMode::add_path:
        if (park != nullptr) {
            park->paths->clear_selection();
        }
        refresh_third_pending = true;
        break;
    default:
        break;
    }
    tool_mode = mode;
    switch (mode) {
    case EditorToolMode::set_terrain_markers:
    case EditorToolMode::modify_terrain_markers:
    case EditorToolMode::paint_terrain_layer:
    case EditorToolMode::erase_terrain_layer:
        show_side_window_tab(EditorSideWindowKind::terrain);
        break;
    case EditorToolMode::add_scenery:
        show_side_window_tab(EditorSideWindowKind::scenery);
        break;
    case EditorToolMode::start_vertex:
    case EditorToolMode::add_vertex:
    case EditorToolMode::insert_vertex:
    case EditorToolMode::add_roll:
    case EditorToolMode::add_sec_type_separator:
    case EditorToolMode::add_seg_style_separator:
    case EditorToolMode::add_four_dimensional_parameter:
    case EditorToolMode::add_track_trigger:
        show_side_window_tab(EditorSideWindowKind::track);
        break;
    case EditorToolMode::add_special_track:
        show_side_window_tab(EditorSideWindowKind::element);
        break;
    case EditorToolMode::add_free_node:
    case EditorToolMode::add_rail_node:
    case EditorToolMode::add_footer:
    case EditorToolMode::add_beam_node:
    case EditorToolMode::add_flange:
    case EditorToolMode::add_beam:
    case EditorToolMode::add_support_prefab:
        show_side_window_tab(EditorSideWindowKind::supports);
        break;
    case EditorToolMode::add_path:
    case EditorToolMode::bulldoze:
    case EditorToolMode::change_path:
    case EditorToolMode::sample_path:
        show_side_window_tab(EditorSideWindowKind::paths);
        break;
    default:
        break;
    }
    refresh_views_and_menu();
    if (tool_mode != EditorToolMode::set_terrain_markers && tool_mode != EditorToolMode::modify_terrain_markers) {
        if (auto* const park = this->park.get(); park != nullptr) {
            if (auto* const terrain = park->terrain.get(); terrain != nullptr) {
                terrain->update_edit_state();
                refresh_views_and_menu();
                refresh_panels();
            }
        }
    }
    engine::gui::update_mouse_cursor_at_pointer();
}

void Editor::finish_construction() {
    active_side_window = nullptr;
    if (auto const builder = side_window_builder(side_window_kind); builder != nullptr) {
        (this->*builder)()->hide();
        active_side_window = nullptr;
    }
    side_window_kind = EditorSideWindowKind::none;
}

void Editor::shutdown() {
    engine::leveled_log()(engine::LogLevel::detail, "%s", "Shutting down editor...\n");
    if (coaster != nullptr) {
        coaster->clear_editor_selection();
        coaster.reset();
        refresh_first_pending = true;
        obtain_views()->refresh_views();
        refresh_menu_pending = true;
        redraw_pending = 1;
        refresh_panels();
    }
    set_tool_mode(EditorToolMode::select_modify);
    finish_construction();
    obtain_toolbar()->hide();
    if (views != nullptr) {
        views->hide();
    }
    if (status_window != nullptr) {
        status_window->hide();
    }
    detach_park();
}

void Editor::load_texture_lists() {
    if (paths_window == nullptr) {
        return;
    }
    auto list = paths_window->find_list_view("edit.path.textures.list");
    if (list.get() == nullptr) {
        return;
    }
    auto const index = list->selected_index();
    Paths* paths = nullptr;
    if (park != nullptr) {
        paths = park->paths.get();
    }
    tool_table->texture_selection.select_texture(paths, index);
}

engine::gui::Window* Editor::obtain_status_window() {
    if (status_window != nullptr) {
        return status_window.get();
    }
    engine::FilePath const path("base:data/gui/editor/statuswindow.xml");
    auto loaded = engine::gui::load_window_file(path, nullptr, nullptr);
    status_window = std::move(loaded);
    return status_window.get();
}

void Editor::create_menu() {
    auto* const views = obtain_views();
    views->splitter->set_mode(settings()->splitter_mode);
    auto const count = views->splitter->pane_count();
    auto* hover = hover_view;
    for (std::int32_t index = 0; index < 4; ++index) {
        auto* const view = views->views[static_cast<std::size_t>(index)].get();
        view->enabled = count > index;
        if (hover == view && !(count > index)) {
            hover = nullptr;
            hover_view = nullptr;
        }
    }
    if (hover != nullptr) {
        refresh_menu_pending = true;
        refresh_panels();
        return;
    }
    EditView* chosen = nullptr;
    if (views->views[0]->enabled) {
        chosen = views->views[0].get();
    } else if (views->views[1]->enabled) {
        chosen = views->views[1].get();
    } else if (views->views[2]->enabled) {
        chosen = views->views[2].get();
    } else if (count >= 4) {
        chosen = views->views[3].get();
    }
    if (chosen != nullptr) {
        hover_view = chosen;
    }
    refresh_menu_pending = true;
    refresh_panels();
}

engine::gui::Window* Editor::create_park_side_window() {
    if (park_side_window != nullptr) {
        return park_side_window.get();
    }
    auto* const callback = create_event_callback(&Editor::handle_gui_event);
    engine::IntrusivePointer<engine::RefObject> callback_reference(callback);
    {
        engine::FilePath const path("base:data/gui/editor/park/parkwindow.xml");
        auto loaded = engine::gui::load_window_file(path, callback, nullptr);
        park_side_window = std::move(loaded);
    }
    park_side_window->set_focuses_default_view(false);
    auto combo_box = park_side_window->find_combo_box_view("edit.park.initialview.combobox");
    if (combo_box.get() != nullptr) {
        combo_box->add_item("Ride View (Closest Coaster, First Train)", false);
        combo_box->add_item("Ride View (Closest Coaster, Closest Train)", false);
        combo_box->add_item("Fly View", false);
        combo_box->add_item("Walk View", false);
        combo_box->refresh_items();
    }
    fit_scroll_view_content(park_side_window.get());
    return park_side_window.get();
}

namespace {
engine::IntrusivePointer<engine::gui::MenuItem> create_menu_entry(char const* text, char const* identifier) {
    auto item = engine::gui::create_empty_menu_item();
    item->set_text_and_identifier(text, identifier);
    return item;
}

void add_menu_entry(engine::gui::MenuItemMenu* menu, char const* text, char const* identifier, MenuShortcut const& shortcut = {}, bool hidden = false) {
    auto item = create_menu_entry(text, identifier);
    shortcut.assign(*item->as_gui_object());
    item->hidden = hidden;
    menu->add_item(item.get());
}

engine::IntrusivePointer<engine::gui::MenuItemMenu> create_titled_menu(char const* title) {
    auto menu = engine::gui::create_menu_item_menu();
    menu->set_text(title);
    return menu;
}
}

void Editor::add_file_menu(engine::gui::MenuBarView* menu_bar) {
    auto menu = create_titled_menu("File");
    menu->as_gui_object()->set_identifier("edit.file.menu");
    add_menu_entry(menu.get(), "New", "edit.file.new", {.key = 'n', .modifier = engine::KeyCode::alt});
    add_menu_entry(menu.get(), "Open...", "edit.file.open", {.key = 'o', .modifier = engine::KeyCode::command});
    {
        auto recent = engine::gui::create_menu_item_menu();
        recent->set_text_and_identifier("Open Recent...", "edit.file.openrecent");
        menu->add_item(recent.get());
    }
    add_menu_entry(menu.get(), "Reload Park", "edit.file.reloadpark", {.key = 'r', .modifier = engine::KeyCode::command, .second_modifier = engine::KeyCode::shift});
    add_menu_entry(menu.get(), "Save", "edit.file.save", {.key = 's', .modifier = engine::KeyCode::command});
    add_menu_entry(menu.get(), "Close Park", "edit.file.close");
    menu->add_separator();
    add_menu_entry(menu.get(), "Save Package...", "edit.file.savepackage");
    add_menu_entry(menu.get(), "Extract Package...", "edit.file.extractpackage");
    menu->add_separator();
    add_menu_entry(menu.get(), "Editor Settings...", "edit.file.preferences");
    add_menu_entry(menu.get(), "Setup...", "edit.file.setup");
    menu->add_separator();
    add_menu_entry(menu.get(), "Leave Editor", "edit.file.end", {.key = 'x', .modifier = engine::KeyCode::alt});
    menu_bar->add_menu(menu.get());
}

namespace {
void add_view_menu(engine::gui::MenuBarView* menu_bar) {
    auto menu = create_titled_menu("View");
    add_menu_entry(menu.get(), "Show Vertex Panel", "edit.view.vertexpanel", {.scan_code = 0x3});
    add_menu_entry(menu.get(), "Show Roll Panel", "edit.view.rollpointpanel", {.scan_code = 0x4});
    add_menu_entry(menu.get(), "Show Supports Panel", "edit.supports.supportspanel", {.scan_code = 0x5});
    add_menu_entry(menu.get(), "Show Free Node Panel", "edit.supports.freenodepanel", {.scan_code = 0x6});
    add_menu_entry(menu.get(), "Show Prefab Panel", "edit.supports.prefabpanel", {.scan_code = 0x7});
    add_menu_entry(menu.get(), "Show 4D Parameter Panel", "edit.view.4dparameterpanel", {.scan_code = 0x8});
    add_menu_entry(menu.get(), "Show Trigger Panel", "edit.view.tracktriggerpanel", {.scan_code = 0x9});
    add_menu_entry(menu.get(), "Show Messages", "edit.view.consolewindow", {.scan_code = 0x11});
    menu_bar->add_menu(menu.get());
}

void add_developer_menu(engine::gui::MenuBarView* menu_bar) {
    auto menu = create_titled_menu("Developer");
    add_menu_entry(menu.get(), "Alphanizer Tool...", "edit.experimental.alphanizer");
    add_menu_entry(menu.get(), "Sound Looper Tool...", "edit.experimental.soundlooper");
    add_menu_entry(menu.get(), "Tree It Tool...", "edit.develop.treeittool.button");
    add_menu_entry(menu.get(), "Unfreeze All Coasters", "edit.develop.unfreezeall.button");
    add_menu_entry(menu.get(), "Freeze All Coasters", "edit.develop.freezeall.button");
    menu_bar->add_menu(menu.get());
}

void add_help_menu(engine::gui::MenuBarView* menu_bar) {
    auto menu = create_titled_menu("Help");
    add_menu_entry(menu.get(), "Show Help", "edit.help.help", {.scan_code = 0x2});
    menu_bar->add_menu(menu.get());
}
}

void Editor::add_edit_menu(engine::gui::MenuBarView* menu_bar) {
    auto menu = create_titled_menu("Edit");
    add_menu_entry(menu.get(), "Undo", "gui.undo", {.key = 'z', .modifier = engine::KeyCode::command});
    add_menu_entry(menu.get(), "Redo", "gui.redo", {.key = 'z', .modifier = engine::KeyCode::shift, .second_modifier = engine::KeyCode::command});
    add_menu_entry(menu.get(), "Invisible", "gui.redo", {.key = 'y', .modifier = engine::KeyCode::command}, true);
    menu->add_separator();
    add_menu_entry(menu.get(), "Copy", "gui.copy", {.key = 'c', .modifier = engine::KeyCode::command});
    add_menu_entry(menu.get(), "Paste", "gui.paste", {.key = 'v', .modifier = engine::KeyCode::command});
    menu->add_separator();
    auto const add_tools = [this](engine::gui::MenuItemMenu* target, std::initializer_list<EditorToolMode> tools) {
        for (auto const tool : tools) {
            auto const names = tool_names(tool);
            auto item = create_menu_entry(names.text, names.name);
            names.shortcut.assign(*item->as_gui_object());
            target->add_item(item.get());
        }
    };
    add_tools(menu.get(),
              {EditorToolMode::select_modify, EditorToolMode::rotate, EditorToolMode::start_vertex, EditorToolMode::add_vertex,
               EditorToolMode::insert_vertex, EditorToolMode::add_roll, EditorToolMode::add_sec_type_separator,
               EditorToolMode::add_seg_style_separator, EditorToolMode::add_four_dimensional_parameter, EditorToolMode::add_track_trigger,
               EditorToolMode::add_special_track, EditorToolMode::click_paste, EditorToolMode::add_scenery});
    auto const add_tool_submenu = [&](char const* title, std::initializer_list<EditorToolMode> tools) {
        auto submenu = create_titled_menu(title);
        add_tools(submenu.get(), tools);
        menu->add_item(submenu.get());
    };
    add_tool_submenu("Supports",
                     {EditorToolMode::add_free_node, EditorToolMode::add_rail_node, EditorToolMode::add_footer, EditorToolMode::add_beam_node,
                      EditorToolMode::add_flange, EditorToolMode::add_beam, EditorToolMode::add_support_prefab});
    add_tool_submenu("Terrain", {EditorToolMode::set_terrain_markers, EditorToolMode::modify_terrain_markers, EditorToolMode::paint_terrain_layer,
                                 EditorToolMode::erase_terrain_layer});
    add_tool_submenu("Paths", {EditorToolMode::add_path, EditorToolMode::bulldoze, EditorToolMode::change_path, EditorToolMode::sample_path});
    menu->add_separator();
    add_menu_entry(menu.get(), "Delete Object", "gui.delete", {.scan_code = 0x4f});
    add_menu_entry(menu.get(), "Invisible", "edit.scenery.reload", {.key = 'r', .modifier = engine::KeyCode::command}, true);
    add_menu_entry(menu.get(), "Invisible", "edit.element.depump", {.key = 'd', .modifier = engine::KeyCode::command}, true);
    add_menu_entry(menu.get(), "Invisible", "edit.track.makestraight", {.key = 's', .modifier = engine::KeyCode::alt}, true);
    add_menu_entry(menu.get(), "Invisible", "edit.track.makestraight2d", {.key = 's', .modifier = engine::KeyCode::alt, .second_modifier = engine::KeyCode::shift}, true);
    add_menu_entry(menu.get(), "Invisible", "edit.coaster.togglefreeze", {.key = 'f', .modifier = engine::KeyCode::command}, true);
    apply_menu_icons(&menu);
    menu_bar->add_menu(menu.get());
}

engine::RefObject* Editor::create_event_callback(bool (Editor::*handler)(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data)) {
    return new engine::gui::ObjectEventCallbackMemberImpl<Editor>(this, handler);
}

void Editor::apply_menu_icons(engine::IntrusivePointer<engine::gui::MenuItemMenu>* menu) {
    for (auto const tool : editor_tool_modes) {
        auto const names = tool_names(tool);
        if (names.name == nullptr || names.name[0] == '\0') {
            continue;
        }
        auto const path = tool_table->tools.icon_path(tool);
        if (path.text.empty()) {
            continue;
        }
        engine::JobState job;
        auto item = menu->get()->find_item(names.name);
        if (item.get() == nullptr) {
            continue;
        }
        auto view = engine::gui::create_menu_view(nullptr, false);
        auto const view_icon_size = view->icon_size;
        auto const icon_size = view_icon_size < 1 ? 10 : view_icon_size;
        auto bitmap = bitmap_cache->cached_bitmap(&job, &path, true);
        if (bitmap.get() != nullptr) {
            item->icons.set_from_bitmap(static_cast<engine::Bitmap*>(bitmap.get()), icon_size, icon_size);
        }
    }
}

void Editor::apply_window_icons(engine::gui::Window* window) {
    for (auto const tool : editor_tool_modes) {
        auto const names = tool_names(tool);
        if (names.name == nullptr || names.name[0] == '\0') {
            continue;
        }
        auto const path = tool_table->tools.icon_path(tool);
        auto button = window->find_tool_button_view(names.name);
        if (!path.text.empty() && button.get() != nullptr) {
            engine::JobState job;
            auto bitmap = bitmap_cache->cached_bitmap(&job, &path, true);
            if (bitmap.get() != nullptr) {
                button->set_icon(static_cast<engine::Bitmap*>(bitmap.get()));
            }
        }
        auto view = window->find_view(names.name);
        if (view.get() == nullptr) {
            continue;
        }
        if (names.label[0] != '\0') {
            view->set_text(names.label);
        }
        if (view->tooltip.empty() && names.tooltip[0] != '\0') {
            view->set_tooltip(names.tooltip);
        }
        if (names.shortcut.key != 0 || names.shortcut.scan_code != 0) {
            names.shortcut.assign_with_hint(*view);
        }
    }
    MenuShortcut{.key = 's', .modifier = engine::KeyCode::alt}.assign_with_hint(*window, "edit.track.makestraight");
    MenuShortcut{.key = 's', .modifier = engine::KeyCode::alt, .second_modifier = engine::KeyCode::shift}.assign_with_hint(*window, "edit.track.makestraight2d");
    MenuShortcut{.key = 'd', .modifier = engine::KeyCode::command}.assign_with_hint(*window, "edit.element.depump");
    MenuShortcut{.key = 'r', .modifier = engine::KeyCode::command}.assign_with_hint(*window, "edit.scenery.reload");
    MenuShortcut{.key = 'f', .modifier = engine::KeyCode::command}.assign_with_hint(*window, "edit.coaster.togglefreeze");
}

engine::gui::Window* Editor::obtain_toolbar() {
    if (toolbar_window != nullptr) {
        return toolbar_window.get();
    }
    auto* const callback = create_event_callback(&Editor::handle_gui_event);
    engine::IntrusivePointer<engine::RefObject> callback_reference(callback);
    {
        engine::FilePath const path("base:data/gui/editor/tabwindow.xml");
        auto loaded = engine::gui::load_window_file(path, callback, nullptr);
        toolbar_window = std::move(loaded);
    }
    auto tab_view = toolbar_window->find_tab_view("edit.tab.tabview");
    if (tab_view.get() == nullptr) {
        engine::Tools::intern_error("No tab view found");
    }
    auto develop_tab = toolbar_window->find_view("develop.tab");
    if (develop_tab.get() == nullptr) {
        engine::Tools::intern_error("No tab item found");
    }
    tab_view->remove_child_view(develop_tab.get());
    auto experimental_tab = toolbar_window->find_view("experimental.tab");
    develop_tab = {};
    if (experimental_tab.get() == nullptr) {
        engine::Tools::intern_error("No tab item found");
    }
    tab_view->remove_child_view(experimental_tab.get());
    auto menu_bar = toolbar_window->find_menu_bar_view("menu.menubar");
    if (menu_bar.get() != nullptr) {
        add_file_menu(menu_bar.get());
        add_edit_menu(menu_bar.get());
        add_view_menu(menu_bar.get());
        if (developer_mode()) {
            add_developer_menu(menu_bar.get());
        }
        add_help_menu(menu_bar.get());
    }
    return toolbar_window.get();
}

namespace {
constexpr std::size_t WEIGHT_SLIDER_COMMAND_INDEX = 2;

constexpr float WEIGHT_ROUNDING_SCALE = 10000.0f;

constexpr double MINIMUM_ROLL_ANGLE = -720.0;

constexpr auto ROLL_EIGHTH_TURN = 45.0;

constexpr auto NEGATIVE_ZERO = -0.0;

constexpr auto QUARTER_TURN = 90.0;

struct ParameterButton {
    char const* identifier;
    double step;
};

constexpr std::array PARAMETER_BUTTONS = {
    ParameterButton{"plus90deg.button", QUARTER_TURN},
    ParameterButton{"plus30deg.button", 30.0},
    ParameterButton{"plus5deg.button", 5.0},
};

constexpr std::array PARAMETER_REVERSE_BUTTONS = {
    ParameterButton{"minus5deg.button", -5.0},
    ParameterButton{"minus30deg.button", -30.0},
    ParameterButton{"minus90deg.button", -QUARTER_TURN},
};

struct RollButton {
    char const* identifier;
    double step;
    bool relative;
};

constexpr std::array ROLL_BUTTONS = {
    RollButton{"plus45deg.button", ROLL_EIGHTH_TURN, true},
    RollButton{"plus10deg.button", 10.0, true},
    RollButton{"plus1deg.button", 1.0, true},
    RollButton{"zerodeg.button", 0.0, false},
    RollButton{"minus1deg.button", -1.0, true},
    RollButton{"minus10deg.button", -10.0, true},
    RollButton{"minus45deg.button", -ROLL_EIGHTH_TURN, true},
};
}

bool Editor::coaster_available() const {
    return static_cast<std::int32_t>(park->coasters.size()) >= 1;
}

void Editor::apply_trigger_panel() {
    if (filling_trigger_panel) {
        return;
    }
    if (park == nullptr || coaster == nullptr) {
        return;
    }
    auto* const panel = panel_windows[TRIGGER_PANEL_INDEX].get();
    if (panel == nullptr) {
        return;
    }
    auto* const trigger_point = coaster->selected_track_trigger_point(nullptr);
    if (trigger_point == nullptr) {
        return;
    }
    std::string name = trigger_point->trigger->name();
    auto trigger_type = trigger_point->trigger_type;
    auto name_changed = false;
    if (panel->get_view_string("name.textfield", &name)) {
        name_changed = name != trigger_point->trigger->name();
    }
    std::int32_t train_event = 0;
    if (panel->get_view_integer("trainevent.combobox", &train_event) &&
        static_cast<std::uint32_t>(train_event) <= static_cast<std::uint32_t>(TriggerType::reset_time_comb)) {
        auto const selected_type = static_cast<TriggerType>(train_event);
        if (trigger_point->trigger_type == selected_type && !name_changed) {
            return;
        }
        trigger_type = selected_type;
    } else if (!name_changed) {
        return;
    }
    auto* const base_track = trigger_point->base_track;
    auto* const park = this->park.get();
    auto const coaster_index = park->coaster_index(coaster.get());
    auto const track_index = coaster->index_of_base_track(base_track);
    auto const point_index = base_track->track_trigger_point_index(trigger_point);
    auto command = create_change_track_trigger_properties_command(park, coaster_index, track_index, point_index, name, trigger_type);
    commit_reference(command.get());
}

bool Editor::handle_trigger_panel_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    auto* const editor = this;
    if (input_blocked()) {
        return false;
    }
    if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::integer_value_changed)) {
        if (!source->has_identifier("trainevent.combobox")) {
            return false;
        }
    } else if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::edit_committed)) {
        if (!source->has_identifier("name.textfield")) {
            return false;
        }
    } else {
        return false;
    }
    editor->apply_trigger_panel();
    return true;
}

void Editor::adjust_parameter(bool relative, double value) {
    if (filling_parameter_panel) {
        return;
    }
    if (panel_windows[PARAMETER_PANEL_INDEX] == nullptr || park == nullptr || !coaster_available()) {
        return;
    }
    if (coaster == nullptr) {
        return;
    }
    auto* const point = coaster->selected_four_dimensional_parameter_point(nullptr);
    if (point == nullptr) {
        return;
    }
    auto const current = point->parameter;
    auto const base = relative ? current : NEGATIVE_ZERO;
    auto const limited = coaster->style->limit_four_dimensional_parameter(base + value, coaster->four_dimensional_center);
    if (limited == current) {
        return;
    }
    auto* const custom_track = point->base_track->as_custom_track();
    engine::JobState job;
    auto* const park = this->park.get();
    auto const coaster_index = park->coaster_index(coaster.get());
    auto const track_index = coaster->index_of_custom_track(custom_track);
    auto const point_index = custom_track->four_dimensional_parameter_point_index(point);
    auto command = create_change_four_dimensional_parameter_command(park, coaster_index, track_index, point_index, limited);
    execute_command(&job, command.get());
}

bool Editor::handle_parameter_panel_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    auto* const editor = this;
    if (input_blocked()) {
        return false;
    }
    if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::pressed)) {
        for (auto const& button : PARAMETER_BUTTONS) {
            if (source->has_identifier(button.identifier)) {
                editor->adjust_parameter(true, button.step);
                return true;
            }
        }
        if (source->has_identifier("zerodeg.button")) {
            editor->adjust_parameter(false, 0.0);
            return true;
        }
        for (auto const& button : PARAMETER_REVERSE_BUTTONS) {
            if (source->has_identifier(button.identifier)) {
                editor->adjust_parameter(true, button.step);
                return true;
            }
        }
        return false;
    }
    if (data->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::edit_committed) || !source->has_identifier("param.textfield")) {
        return false;
    }
    if (editor->filling_parameter_panel || editor->panel_windows[PARAMETER_PANEL_INDEX] == nullptr || editor->park == nullptr ||
        !coaster_available() || editor->coaster == nullptr) {
        return true;
    }
    if (editor->coaster->selected_four_dimensional_parameter_point(nullptr) == nullptr) {
        return true;
    }
    double value = 0;
    editor->panel_windows[PARAMETER_PANEL_INDEX]->get_view_numeric("param.textfield", &value);
    editor->adjust_parameter(false, value);
    return true;
}

void Editor::apply_vertex_panel() {
    if (filling_vertex_panel) {
        return;
    }
    auto* const panel = panel_windows[VERTEX_PANEL_INDEX].get();
    if (panel == nullptr || park == nullptr || !coaster_available() || coaster == nullptr) {
        return;
    }
    auto* const vertex = coaster->selected_vertex(nullptr);
    if (vertex == nullptr) {
        return;
    }
    engine::Vector3<double> position{};
    double weight = 1.0;
    auto strict = false;
    auto locked = false;
    panel->get_view_numeric("posx.textfield", &position.x);
    panel->get_view_numeric("posy.textfield", &position.y);
    panel->get_view_numeric("posz.textfield", &position.z);
    panel->get_view_numeric("weight.textfield", &weight);
    panel->get_view_boolean("locked.checkbox", &locked);
    panel->get_view_boolean("strict.checkbox", &strict);
    position = {.x = unit_system().get()->length_from_unit(position.x),
                .y = unit_system().get()->length_from_unit(position.y),
                .z = unit_system().get()->length_from_unit(position.z)};
    weight = limit_vertex_weight(weight);
    auto* const owner_track = vertex->owner_track;
    auto const track_index = coaster->index_of_custom_track(owner_track);
    auto const vertex_index = owner_track->vertex_index(vertex);
    strict = strict && owner_track->is_free_vertex(vertex_index);
    engine::JobState job;
    auto* const park = this->park.get();
    auto const coaster_index = park->coaster_index(coaster.get());
    auto command = VertexPropertiesCommand::create(park, coaster_index, track_index, vertex_index, position, weight, locked, strict);
    execute_command(&job, command.get());
}

void Editor::set_vertex_weight(double weight) {
    auto* const panel = panel_windows[VERTEX_PANEL_INDEX].get();
    if (panel == nullptr) {
        return;
    }
    panel->set_view_numeric("weight.textfield", weight);
    apply_vertex_panel();
}

bool Editor::handle_vertex_panel_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    auto* const editor = this;
    if (input_blocked()) {
        return false;
    }
    switch (static_cast<engine::gui::ViewEvent>(data->type)) {
    case engine::gui::ViewEvent::pressed:
        if (source->has_identifier("gui.help")) {
            HelpBrowser::open_page("pages/vertexpanel.html");
            return true;
        }
        if (source->has_identifier("resetweight.button")) {
            editor->set_vertex_weight(1.0);
            return true;
        }
        if (source->has_identifier("curveweight.button")) {
            editor->set_vertex_weight(0x1.6a09e667f3bcdp-1);
            return true;
        }
        if (source->has_identifier("locked.checkbox") || source->has_identifier("strict.checkbox")) {
            editor->apply_vertex_panel();
            return true;
        }
        return false;
    case engine::gui::ViewEvent::numeric_value_changed: {
        if (!source->has_identifier("weight.slider")) {
            return false;
        }
        auto* const command = editor->pending_commands[WEIGHT_SLIDER_COMMAND_INDEX].get();
        if (command == nullptr) {
            return true;
        }
        auto const weight = vertex_weight_from_slider_value(engine::gui::object_event_number(data));
        auto const scaled = static_cast<float>(weight) * WEIGHT_ROUNDING_SCALE;
        auto const lower = std::floor(scaled);
        auto const upper = std::ceil(scaled);
        auto const rounded = !(scaled - lower >= 0.5f) ? lower : upper;
        static_cast<ExtendedModifyParkCommand*>(command)->modify_to(static_cast<double>(rounded / WEIGHT_ROUNDING_SCALE));
        if (editor->park != nullptr) {
            editor->park->update_changes(nullptr);
        }
        editor->refresh_view_pending = true;
        editor->refresh_second_pending = true;
        editor->refresh_first_pending = true;
        editor->refresh_third_pending = true;
        editor->obtain_views()->refresh_views();
        editor->refresh_menu_pending = true;
        editor->redraw_pending = 1;
        editor->refresh_panels();
        return true;
    }
    case engine::gui::ViewEvent::edit_committed:
        if (source->has_identifier("posx.textfield") || source->has_identifier("posy.textfield") || source->has_identifier("posz.textfield") ||
            source->has_identifier("weight.textfield")) {
            editor->apply_vertex_panel();
            return true;
        }
        return false;
    case engine::gui::ViewEvent::drag_started: {
        if (!source->has_identifier("weight.slider")) {
            return false;
        }
        auto* const park = editor->park.get();
        if (park == nullptr || editor->pending_commands[WEIGHT_SLIDER_COMMAND_INDEX] != nullptr || editor->coaster == nullptr) {
            return true;
        }
        auto const coaster_index = park->coaster_index(editor->coaster.get());
        auto command = create_weight_slider_command(park, coaster_index);
        editor->pending_commands[WEIGHT_SLIDER_COMMAND_INDEX].reset(command.release_ownership());
        static_cast<ExtendedModifyParkCommand*>(editor->pending_commands[WEIGHT_SLIDER_COMMAND_INDEX].get())->start_modifying();
        return true;
    }
    case engine::gui::ViewEvent::drag_ended: {
        if (!source->has_identifier("weight.slider")) {
            return false;
        }
        auto* const command = editor->pending_commands[WEIGHT_SLIDER_COMMAND_INDEX].get();
        if (command == nullptr) {
            return true;
        }
        static_cast<ExtendedModifyParkCommand*>(command)->stop_modifying();
        editor->commit_reference(editor->pending_commands[WEIGHT_SLIDER_COMMAND_INDEX].get());
        editor->pending_commands[WEIGHT_SLIDER_COMMAND_INDEX].reset();
        return true;
    }
    default:
        return false;
    }
}

void Editor::apply_roll_point(bool angle_changed, bool relative, bool vertical_changed, bool vertical, bool strict_changed, bool strict, double angle_delta) {
    if (filling_roll_panel) {
        return;
    }
    auto* const panel = panel_windows[ROLLPOINT_PANEL_INDEX].get();
    if (panel == nullptr || park == nullptr || !coaster_available() || coaster == nullptr) {
        return;
    }
    auto* const roll_point = coaster->selected_roll_point(nullptr);
    if (roll_point == nullptr) {
        return;
    }
    auto angle = roll_point->angle_in_degrees;
    auto const previous_vertical = roll_point->vertical;
    auto const previous_strict = roll_point->strict;
    if (angle_changed) {
        panel->get_view_numeric("angle.textfield", &angle);
        auto const sum = (relative ? angle : NEGATIVE_ZERO) + angle_delta;
        auto const limited = std::fmin(sum, 720.0);
        angle = sum > MINIMUM_ROLL_ANGLE ? limited : MINIMUM_ROLL_ANGLE;
    }
    auto const new_vertical = vertical_changed ? vertical : previous_vertical != 0;
    auto const new_strict = strict_changed ? strict : previous_strict != 0;
    auto* const custom_track = roll_point->base_track->as_custom_track();
    engine::JobState job;
    auto* const park = this->park.get();
    auto const coaster_index = park->coaster_index(coaster.get());
    auto const track_index = coaster->index_of_custom_track(custom_track);
    auto const point_index = custom_track->roll_point_index(roll_point, true, true);
    auto command = create_change_roll_point_command(park, coaster_index, track_index, point_index, angle, new_vertical, new_strict);
    execute_command(&job, command.get());
}

void Editor::remove_lateral_g_force() {
    auto* const coaster = this->coaster.get();
    if (coaster == nullptr) {
        return;
    }
    auto* const roll_point = coaster->selected_roll_point(nullptr);
    if (roll_point == nullptr) {
        return;
    }
    auto* const base_track = roll_point->base_track;
    if (base_track == nullptr) {
        return;
    }
    auto* const custom_track = dynamic_cast<CustomTrack*>(base_track);
    if (custom_track == nullptr) {
        return;
    }
    auto const index = coaster->index_of_base_track(base_track);
    if (index == -1) {
        return;
    }
    auto const* const track = &coaster->track_at(static_cast<std::uint32_t>(index));
    auto const previous_angle = roll_point->angle_in_degrees;
    auto const previous_vertical = roll_point->vertical;
    double angle;
    bool vertical;
    double acceleration;
    coaster->optimize_roll_point_angle(track, custom_track, roll_point, 10.0, -90.0, 90.0, &angle, &vertical, &acceleration);
    coaster->optimize_roll_point_angle(track, custom_track, roll_point, 1.0, -9.0, 9.0, &angle, &vertical, nullptr);
    roll_point->vertical = previous_vertical;
    roll_point->angle_in_degrees = previous_angle;
    apply_roll_point(true, false, true, vertical, false, false, angle);
}

void Editor::apply_roll_angle() {
    if (filling_roll_panel) {
        return;
    }
    auto* const panel = panel_windows[ROLLPOINT_PANEL_INDEX].get();
    if (panel == nullptr || coaster == nullptr) {
        return;
    }
    if (coaster->selected_roll_point(nullptr) == nullptr) {
        return;
    }
    double angle = 0;
    auto strict = false;
    auto plane = false;
    panel->get_view_numeric("angle.textfield", &angle);
    panel->get_view_boolean("xyplane.checkbox", &plane);
    panel->get_view_boolean("strict.checkbox", &strict);
    apply_roll_point(true, false, true, plane, true, strict, angle);
}

bool Editor::handle_rollpoint_panel_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    auto* const editor = this;
    if (input_blocked()) {
        return false;
    }
    if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::edit_committed)) {
        if (!source->has_identifier("angle.textfield")) {
            return false;
        }
        editor->apply_roll_angle();
        return true;
    }
    if (data->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::pressed)) {
        return false;
    }
    if (source->has_identifier("gui.help")) {
        HelpBrowser::open_page("pages/rollpanel.html");
        return true;
    }
    for (auto const& button : ROLL_BUTTONS) {
        if (source->has_identifier(button.identifier)) {
            editor->apply_roll_point(true, button.relative, false, false, false, false, button.step);
            return true;
        }
    }
    if (source->has_identifier("xyplane.checkbox")) {
        auto* const view = source->as_view();
        if (view == nullptr) {
            return false;
        }
        auto const checked = view->boolean_value();
        editor->apply_roll_point(false, false, true, checked, false, false, 0.0);
        return true;
    }
    if (source->has_identifier("strict.checkbox")) {
        auto* const view = source->as_view();
        if (view == nullptr) {
            return false;
        }
        auto const checked = view->boolean_value();
        editor->apply_roll_point(false, false, false, false, true, checked, 0.0);
        return true;
    }
    if (source->has_identifier("nolatgforce.button")) {
        editor->remove_lateral_g_force();
        return true;
    }
    return false;
}

namespace {
constexpr std::int32_t PANEL_SCREEN_MARGIN = 100;
}

engine::gui::Window* Editor::load_panel(std::size_t index, EditorEventHandler handler, char const* panel_path) {
    auto* const callback = create_event_callback(handler);
    engine::IntrusivePointer<engine::RefObject> callback_reference(callback);
    {
        engine::FilePath const path(panel_path);
        auto loaded = engine::gui::load_window_file(path, callback, nullptr);
        panel_windows[index] = std::move(loaded);
    }
    return panel_windows[index].get();
}

void Editor::show_track_panel(std::size_t index, bool Editor::* guard, engine::gui::Window* (Editor::*obtain)(), bool toggles) {
    auto* const previous = panel_windows[index].get();
    auto* const window = (this->*obtain)();
    if (window->is_open()) {
        if (toggles) {
            window->hide();
        }
        return;
    }
    FlagGuard flag_guard(this->*guard);
    if (previous == nullptr) {
        place_panel(window, panel_window_uuid(index), index == INSTANCE_PANEL_INDEX);
    }
    window->show();
    refresh_menu_pending = true;
    refresh_panels();
}

std::string_view Editor::panel_window_uuid(std::size_t panel_index) {
    switch (panel_index) {
    case INSTANCE_PANEL_INDEX:
        return "46A02FE8-2E5D-48A1-B5E6-49257C6A7446";
    case OVERVIEW_PANEL_INDEX:
        return "9AC60FB8-5177-4FA2-AB5F-2B868441486A";
    case VERTEX_PANEL_INDEX:
        return "EAF4419C-3D7A-4733-A71C-A7B4BCE0BD01";
    case ROLLPOINT_PANEL_INDEX:
        return "A775BD5A-2DEB-434B-8737-74CB4B01F54E";
    case PARAMETER_PANEL_INDEX:
        return "A2C08451-30D8-4842-B34D-9D3DCC6875AE";
    case TRIGGER_PANEL_INDEX:
        return "3379D6D8-A9DF-4F9D-8A30-06F93F706CCB";
    case SUPPORT_SETTINGS_PANEL_INDEX:
        return "0DC1B451-4850-483D-8D33-D4D6640CA666";
    case FREE_NODE_PANEL_INDEX:
        return "99615352-189C-43F3-B575-5F2AF50D41E5";
    case PREFAB_PANEL_INDEX:
        return "35DE4FFA-9C49-4943-9A36-2652C0CFCD3B";
    default:
        return {};
    }
}

void Editor::remember_panel_rects() const {
    for (std::size_t index = 0; index != panel_windows.size(); ++index) {
        if (panel_windows[index] != nullptr) {
            panel_windows[index]->remember_rect(panel_window_uuid(index));
        }
    }
    if (overlay_panel != nullptr) {
        overlay_panel->remember_rect("6929a176-a5f3-4627-9c52-4659484bf5ec");
    }
}

void Editor::place_panel(engine::gui::Window* window, std::string_view uuid, bool restores_size) {
    if (window->restore_rect(uuid, restores_size)) {
        return;
    }
    auto const pointer = engine::gui::GuiPointerState::current_position();
    auto const* const size = engine::gui::screen_size();
    auto const scale = engine::gui::scale();
    auto const x = static_cast<std::int32_t>(scale * static_cast<float>(20) + static_cast<float>(pointer.x));
    auto const y = static_cast<std::int32_t>(scale * static_cast<float>(-5) + static_cast<float>(pointer.y));
    auto const limited_x = size->width - PANEL_SCREEN_MARGIN < x ? size->width - PANEL_SCREEN_MARGIN : x;
    auto const limited_y = size->height - PANEL_SCREEN_MARGIN < y ? size->height - PANEL_SCREEN_MARGIN : y;
    window->set_frame(limited_x > 0 ? limited_x : 0, limited_y > 0 ? limited_y : 0, window->rect.width, window->rect.height);
}

engine::gui::Window* Editor::obtain_instance_panel() {
    if (panel_windows[INSTANCE_PANEL_INDEX] == nullptr) {
        load_panel(INSTANCE_PANEL_INDEX, &Editor::handle_instance_panel_event, "base:data/gui/editor/scenery/instanceproperties.xml");
    }
    auto* const panel = panel_windows[INSTANCE_PANEL_INDEX].get();
    color_axis_labels(panel, {"pos", "scale", "rot"});
    return panel;
}

void Editor::color_axis_labels(engine::gui::Window* panel, std::initializer_list<std::string_view> quantities) {
    using AxisColors = std::array<std::uint32_t, 3>;
    auto const colors = engine::gui::is_dark_skin() ? AxisColors{0xff5064ff, 0xff0aff0a, 0xffffaa8c} : AxisColors{0xff0000e6, 0xff007d00, 0xffff0000};
    constexpr std::string_view axes = "xyz";
    for (auto const quantity : quantities) {
        for (std::size_t axis = 0; axis != axes.size(); ++axis) {
            auto const label = std::string(quantity) + axes[axis];
            panel->set_view_color((label + ".label").c_str(), colors[axis]);
            panel->set_view_color((label + "unit.label").c_str(), colors[axis]);
        }
    }
}

engine::gui::Window* Editor::obtain_overview_panel() {
    if (panel_windows[OVERVIEW_PANEL_INDEX] != nullptr) {
        return panel_windows[OVERVIEW_PANEL_INDEX].get();
    }
    auto* const panel = load_panel(OVERVIEW_PANEL_INDEX, &Editor::handle_overview_panel_event, "base:data/gui/editor/scenery/overview.xml");
    place_panel(panel, panel_window_uuid(OVERVIEW_PANEL_INDEX), true);
    return panel;
}

engine::gui::Window* Editor::obtain_vertex_panel() {
    if (panel_windows[VERTEX_PANEL_INDEX] != nullptr) {
        return panel_windows[VERTEX_PANEL_INDEX].get();
    }
    auto* const panel = load_panel(VERTEX_PANEL_INDEX, &Editor::handle_vertex_panel_event, "base:data/gui/editor/vertexpanel.xml");
    color_axis_labels(panel, {"pos"});
    return panel;
}

engine::gui::Window* Editor::obtain_rollpoint_panel() {
    if (panel_windows[ROLLPOINT_PANEL_INDEX] != nullptr) {
        return panel_windows[ROLLPOINT_PANEL_INDEX].get();
    }
    return load_panel(ROLLPOINT_PANEL_INDEX, &Editor::handle_rollpoint_panel_event, "base:data/gui/editor/rollpointpanel.xml");
}

engine::gui::Window* Editor::obtain_parameter_panel() {
    if (panel_windows[PARAMETER_PANEL_INDEX] != nullptr) {
        return panel_windows[PARAMETER_PANEL_INDEX].get();
    }
    return load_panel(PARAMETER_PANEL_INDEX, &Editor::handle_parameter_panel_event, "base:data/gui/editor/track/4dparameterpanel.xml");
}

engine::gui::Window* Editor::obtain_trigger_panel() {
    if (panel_windows[TRIGGER_PANEL_INDEX] != nullptr) {
        return panel_windows[TRIGGER_PANEL_INDEX].get();
    }
    auto* const callback = create_event_callback(&Editor::handle_trigger_panel_event);
    engine::IntrusivePointer<engine::RefObject> callback_reference(callback);
    {
        engine::FilePath const path("base:data/gui/editor/track/triggerpanel.xml");
        auto loaded = engine::gui::load_window_file(path, callback, nullptr);
        panel_windows[TRIGGER_PANEL_INDEX] = std::move(loaded);
    }
    auto combo_box = panel_windows[TRIGGER_PANEL_INDEX]->find_combo_box_view("trainevent.combobox");
    if (combo_box.get() != nullptr) {
        combo_box->clear_items(false);
        combo_box->add_item("None", false);
        combo_box->add_item("Unlock Spinning", false);
        combo_box->add_item("Lock Spinning", false);
        combo_box->add_item("Unlock Swinging", false);
        combo_box->add_item("Lock Swinging", false);
        combo_box->add_item("Reset Time Comb", false);
        combo_box->refresh_items();
    }
    return panel_windows[TRIGGER_PANEL_INDEX].get();
}

void Editor::show_instance_panel() {
    show_track_panel(INSTANCE_PANEL_INDEX, &Editor::filling_instance_panel, &Editor::obtain_instance_panel, false);
}

void Editor::show_vertex_panel(bool toggles) {
    show_track_panel(VERTEX_PANEL_INDEX, &Editor::filling_vertex_panel, &Editor::obtain_vertex_panel, toggles);
}

void Editor::show_rollpoint_panel(bool toggles) {
    show_track_panel(ROLLPOINT_PANEL_INDEX, &Editor::filling_roll_panel, &Editor::obtain_rollpoint_panel, toggles);
}

void Editor::show_parameter_panel(bool toggles) {
    show_track_panel(PARAMETER_PANEL_INDEX, &Editor::filling_parameter_panel, &Editor::obtain_parameter_panel, toggles);
}

void Editor::show_trigger_panel(bool toggles) {
    show_track_panel(TRIGGER_PANEL_INDEX, &Editor::filling_trigger_panel, &Editor::obtain_trigger_panel, toggles);
}

struct PickedTrackPosition {
    NLCoaster* coaster = nullptr;
    BaseTrack* base_track = nullptr;
    double vertex_span_position = 0;
};

bool Editor::locate_track_position(engine::IntrusivePointer<PickObject> const& pick, std::int64_t index, double distance,
                                     engine::Vector3<float> const& hit_position, PickedTrackPosition& located) {
    if (pick.get() == nullptr) {
        return false;
    }
    auto* const track_pick = dynamic_cast<CustomTrackPickObject*>(pick.get());
    if (track_pick == nullptr) {
        return false;
    }
    auto* const base_track = track_pick->base_track;
    if (base_track == nullptr) {
        return false;
    }
    auto* const coaster = const_cast<NLCoaster*>(base_track->coaster());
    if (coaster != this->coaster.get()) {
        return false;
    }
    auto const first = track_pick->is_first_pick(static_cast<std::uint64_t>(index));
    auto const segment = track_pick->is_segment_pick(static_cast<std::uint64_t>(index));
    if (!(first || segment)) {
        return false;
    }
    auto const point = widened(hit_position);
    double step_coord;
    if (!base_track->nearest_step_coord(first ? TrackTrace::heartline : TrackTrace::center, true, &point, &step_coord, distance)) {
        return false;
    }
    located.vertex_span_position = base_track->vertex_span_position_from_step_coord({.value = step_coord});
    located.coaster = coaster;
    located.base_track = base_track;
    return true;
}

bool Editor::pick_track_position(EditView* edit_view, engine::gui::Point const* point, std::int32_t* coaster_index, std::int32_t* custom_track_index,
                                   double* position) {
    std::int64_t index;
    double distance;
    engine::Vector3<float> hit_position;
    auto const pick = pick_object_under_cursor(edit_view, point, &index, &distance, &hit_position);
    PickedTrackPosition located;
    if (!locate_track_position(pick, index, distance, hit_position, located)) {
        return false;
    }
    pick_hint = hit_position;
    reset_selection();
    *coaster_index = park->coaster_index(located.coaster);
    *custom_track_index = located.coaster->index_of_custom_track(located.base_track);
    *position = located.vertex_span_position;
    return true;
}

bool Editor::pick_separator_track_position(EditView* edit_view, engine::gui::Point const* point, std::int32_t action, std::uint8_t const*,
                                             std::int32_t* coaster_index, std::int32_t* custom_track_index, double* position) {
    if (action == 0) {
        return false;
    }
    if (coaster == nullptr) {
        return false;
    }
    if (!confirm_view_display(edit_view, EditViewLayer::separators | EditViewLayer::track, true)) {
        return false;
    }
    return pick_track_position(edit_view, point, coaster_index, custom_track_index, position);
}

bool Editor::pick_support_track_position(EditView* edit_view, engine::gui::Point const* point, std::int32_t action, std::uint8_t const*,
                                           std::int32_t* coaster_index, std::int32_t* custom_track_index, double* position) {
    if (action == 0) {
        return false;
    }
    if (coaster == nullptr) {
        return false;
    }
    if (!confirm_view_display(edit_view, EditViewLayer::supports | EditViewLayer::track | EditViewLayer::support_nodes, true)) {
        return false;
    }
    return pick_track_position(edit_view, point, coaster_index, custom_track_index, position);
}

void Editor::add_rail_node_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action) {
    std::int32_t coaster_index;
    std::int32_t track_index;
    double vertex_span_position;
    if (!pick_support_track_position(edit_view, point, action, nullptr, &coaster_index, &track_index, &vertex_span_position)) {
        return;
    }
    auto* const park = this->park.get();
    auto const& settings = support_settings;
    engine::FilePath const path;
    auto command = AddSupportTrackPointCommand::create(park, coaster_index, track_index, vertex_span_position, settings.rail_connector_size,
                                                         static_cast<std::uint32_t>(settings.rail_connector_style), settings.color_mode,
                                                         static_cast<std::uint32_t>(settings.color), settings.dims_tunnel, &path, nullptr);
    commit_reference(command.get());
}

void Editor::add_roll_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action) {
    if (action == 0) {
        return;
    }
    if (coaster == nullptr) {
        return;
    }
    if (!confirm_view_display(edit_view, EditViewLayer::roll_points | EditViewLayer::track, true)) {
        return;
    }
    std::int64_t index;
    double distance;
    engine::Vector3<float> hit_position;
    auto const pick = pick_object_under_cursor(edit_view, point, &index, &distance, &hit_position);
    PickedTrackPosition located;
    if (!locate_track_position(pick, index, distance, hit_position, located)) {
        return;
    }
    pick_hint = hit_position;
    reset_selection();
    auto* const park = this->park.get();
    auto const coaster_index = park->coaster_index(located.coaster);
    auto const custom_track_index = located.coaster->index_of_custom_track(located.base_track);
    auto command = AddRollPointCommand::create(park, coaster_index, custom_track_index, located.vertex_span_position, 0.0, false, false, true, false);
    commit_reference(command.get());
}

void Editor::add_sec_type_separator_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action) {
    if (park == nullptr) {
        return;
    }
    std::int32_t coaster_index;
    std::int32_t custom_track_index;
    double position;
    if (!pick_separator_track_position(edit_view, point, action, nullptr, &coaster_index, &custom_track_index, &position)) {
        return;
    }
    auto command = create_add_section_type_separator_command(park.get(), coaster_index, custom_track_index, position);
    commit_reference(command.get());
}

void Editor::add_seg_style_separator_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action) {
    if (park == nullptr) {
        return;
    }
    std::int32_t coaster_index;
    std::int32_t custom_track_index;
    double position;
    if (!pick_separator_track_position(edit_view, point, action, nullptr, &coaster_index, &custom_track_index, &position)) {
        return;
    }
    auto command = create_add_segment_style_separator_command(park.get(), coaster_index, custom_track_index, position);
    commit_reference(command.get());
}

void Editor::add_four_dimensional_parameter_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action) {
    if (action == 0) {
        return;
    }
    if (coaster == nullptr) {
        return;
    }
    if (!confirm_view_display(edit_view, EditViewLayer::additional_points | EditViewLayer::track, true)) {
        return;
    }
    std::int64_t index;
    double distance;
    engine::Vector3<float> hit_position;
    auto const pick = pick_object_under_cursor(edit_view, point, &index, &distance, &hit_position);
    PickedTrackPosition located;
    if (!locate_track_position(pick, index, distance, hit_position, located)) {
        return;
    }
    pick_hint = hit_position;
    reset_selection();
    auto const parameter = located.coaster->default_four_dimensional_parameter;
    auto* const park = this->park.get();
    auto const coaster_index = park->coaster_index(located.coaster);
    auto const custom_track_index = located.coaster->index_of_custom_track(located.base_track);
    auto command =
        create_add_four_dimensional_parameter_point_command(park, coaster_index, custom_track_index, located.vertex_span_position, parameter, true);
    commit_reference(command.get());
}

void Editor::add_track_trigger_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action) {
    if (action == 0) {
        return;
    }
    if (coaster == nullptr) {
        return;
    }
    if (!confirm_view_display(edit_view, EditViewLayer::additional_points | EditViewLayer::track, true)) {
        return;
    }
    engine::JobState job_state;
    std::int64_t index;
    double distance;
    engine::Vector3<float> hit_position;
    auto const pick = pick_object_under_cursor(edit_view, point, &index, &distance, &hit_position);
    PickedTrackPosition located;
    if (!locate_track_position(pick, index, distance, hit_position, located)) {
        return;
    }
    pick_hint = hit_position;
    reset_selection();
    std::string trigger_name;
    unique_track_trigger_name(coaster.get(), &trigger_name);
    auto* const park = this->park.get();
    auto const coaster_index = park->coaster_index(coaster.get());
    auto const custom_track_index = coaster->index_of_custom_track(located.base_track);
    auto command = AddTrackTriggerPointCommand::create(park, coaster_index, custom_track_index, located.vertex_span_position, true, trigger_name, TriggerType::none);
    execute_command(&job_state, command.get());
}

namespace {
constexpr std::uint32_t vertices_shown_flag = 0x80;

constexpr std::uint8_t SHIFT_BIT = 1;
}

engine::Vector3<double> Editor::second_corner_position() const {
    return widened(second_buffer_corner);
}

void Editor::connect_from_special_track(engine::JobState* job) {
    auto* const special_track = coaster->special_track_at_index(vertex_tool_track_index);
    auto const previous_count = static_cast<std::int32_t>(special_track->previous_connections.size());
    auto const connection_index = vertex_tool_vertex_index;
    auto const track_count = static_cast<std::int32_t>(coaster->custom_tracks.size());
    auto* const park = this->park.get();
    auto const coaster_index = park->coaster_index(coaster.get());
    auto const position = second_corner_position();
    auto add_command = AddVertexCommand::create(park, coaster_index, track_count, 0, &position, false, true, false, VERTEX_WEIGHT);
    if (this->park != nullptr) {
        this->park->begin_undo_group(job);
    }
    ++command_group_depth;
    execute_command(job, add_command.get());
    auto const current_index = vertex_tool_vertex_index;
    if (current_index >= 0 && current_index < previous_count) {
        auto* const connect_park = this->park.get();
        auto const connect_coaster_index = connect_park->coaster_index(coaster.get());
        auto connect_command = ConnectCommand::create(connect_park, connect_coaster_index, NO_INDEX, track_count, vertex_tool_track_index,
                                                        vertex_tool_vertex_index, NO_INDEX, NO_INDEX);
        execute_command(job, connect_command.get());
    } else {
        auto const next_connection_index = connection_index - previous_count;
        if (next_connection_index >= 0 && next_connection_index < static_cast<std::int32_t>(special_track->next_connections.size())) {
            auto* const connect_park = this->park.get();
            auto const connect_coaster_index = connect_park->coaster_index(coaster.get());
            auto connect_command = ConnectCommand::create(connect_park, connect_coaster_index, track_count, NO_INDEX, NO_INDEX, NO_INDEX,
                                                            vertex_tool_track_index, next_connection_index);
            execute_command(job, connect_command.get());
        }
    }
    end_command_group(job, add_command->name());
}

void Editor::vertex_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action, std::uint8_t const* modifiers,
                                  EditorToolMode mode) {
    engine::JobState job;
    auto const starts_vertex = mode == EditorToolMode::start_vertex;
    auto const appends_vertex = mode != EditorToolMode::insert_vertex;
    if (coaster == nullptr) {
        return;
    }
    auto const modifier_bits = *modifiers;
    if (vertex_tool_track_index == NO_INDEX) {
        vertex_tool_moved(edit_view, point, mode);
    }
    [&] {
        if (action == 0) {
            return;
        }
        if (!confirm_view_display(edit_view, EditViewLayer::vertices, false)) {
            return;
        }
        if (coaster == nullptr) {
            return;
        }
        auto const shift_pressed = ((modifier_bits >> 1) & SHIFT_BIT) != 0;
        auto const uses_pick_surface = appends_vertex || shift_pressed;
        auto const* const active_view = edit_view->active_view;
        auto const orthogonal_unlocked = !active_view->orthogonal || active_view->orthogonal_flag;
        auto const pick_mode = uses_pick_surface && orthogonal_unlocked ? PickPositionMode::closest_object | PickPositionMode::snap : PickPositionMode::snap;
        auto const extra_distance = static_cast<float>(coaster->style->above_terrain_vertex_height);
        auto const pick = pick_editor_position(park.get(), edit_view, &pick_mode, &pick_hint, static_cast<float>(point->x),
                                               static_cast<float>(point->y), extra_distance);
        if (pick.hit == 0) {
            return;
        }
        second_buffer_corner = pick.position;
        pick_hint = pick.position;
        if (vertex_tool_special_track_hovered && vertex_tool_track_index != NO_INDEX) {
            connect_from_special_track(&job);
            return;
        }
        auto const starts_or_shifts = starts_vertex || shift_pressed;
        auto* coaster = this->coaster.get();
        auto const custom_track_count = static_cast<std::int32_t>(coaster->custom_tracks.size());
        auto begin_new_track = [&] {
            vertex_tool_track_index = custom_track_count;
            vertex_tool_vertex_index = 0;
        };
        if (starts_or_shifts || custom_track_count == 0) {
            if (uses_pick_surface) {
                begin_new_track();
            }
        } else if (vertex_tool_track_index == NO_INDEX && uses_pick_surface) {
            begin_new_track();
        }
        auto const track_index = vertex_tool_track_index;
        if (track_index < 0) {
            return;
        }
        coaster = this->coaster.get();
        auto const current_count = static_cast<std::int32_t>(coaster->custom_tracks.size());
        if (track_index > current_count) {
            return;
        }
        auto const requested_index = vertex_tool_vertex_index;
        if (requested_index == NO_INDEX) {
            return;
        }
        if (track_index < current_count) {
            auto* const track = coaster->custom_track_at(track_index);
            auto const vertex_count = static_cast<std::int32_t>(track->vertices.size());
            auto const stored_index = vertex_tool_vertex_index;
            auto clamped = stored_index < vertex_count ? stored_index : vertex_count;
            clamped = stored_index > 0 ? clamped : 0;
            vertex_tool_vertex_index = clamped;
            coaster = this->coaster.get();
        } else {
            ASSERT(requested_index == 0);
        }
        auto* const park = this->park.get();
        auto const coaster_index = park->coaster_index(coaster);
        auto const position = second_corner_position();
        {
            auto command = AddVertexCommand::create(park, coaster_index, vertex_tool_track_index, vertex_tool_vertex_index, &position, false, true, false,
                                                      VERTEX_WEIGHT);
            execute_command(&job, command.get());
        }
        if (starts_or_shifts) {
            set_tool_mode(EditorToolMode::add_vertex);
            refresh_panels();
        }
    }();
    vertex_tool_vertex_index = NO_INDEX;
    vertex_tool_track_index = NO_INDEX;
    vertex_tool_special_track_hovered = false;
    vertex_preview_shown = false;
}

namespace {
constexpr auto ONE_HALF = 0.5f;
}

SpecialTrackConnection const& Editor::checked_connection(std::vector<SpecialTrackConnection> const& connections, std::size_t index) {
    ASSERT_VECTOR_INDEX(index, connections.size());
    return connections[index];
}

namespace {
EditObject* obtain_hover_edit_object(Editor* editor) {
    if (editor->hover_edit_object == nullptr) {
        editor->hover_edit_object = std::make_unique<EditObject>();
    }
    return editor->hover_edit_object.get();
}
}

struct VertexSearch {
    std::int32_t vertex_index = NO_INDEX;
    std::int32_t track_index = NO_INDEX;
    bool special_track = false;
    std::int32_t second_vertex_index = NO_INDEX;
    std::int32_t segment_track_index = NO_INDEX;
    engine::Vector3<float> start;
    engine::Vector3<float> end;
    engine::Vector3<float> projected_start;
    engine::Vector3<float> projected_end;
    float end_squared_distance = FLT_MAX;
};

namespace {
struct VertexCandidate {
    engine::Vector3<float> position;
    engine::Vector3<float> projected;
    float squared_distance = 0;
};

bool project_candidate(EditView const* edit_view, engine::Vector3<float> const& position, engine::Vector3<float> const& query, VertexCandidate& candidate) {
    candidate.position = position;
    candidate.projected = position;
    if (!edit_view->active_view->project_to_near_plane(candidate.projected)) {
        return false;
    }
    candidate.squared_distance = engine::squared_distance(candidate.projected, query);
    return true;
}
}

void Editor::search_free_ends(EditView* edit_view, engine::Vector3<float> const& query, VertexSearch& search) {
    auto best_squared_distance = FLT_MAX;
    std::int32_t best_vertex = NO_INDEX;
    std::int32_t best_track = NO_INDEX;
    auto special_best = false;
    auto const custom_track_count = coaster->custom_tracks.size();
    if (static_cast<std::int32_t>(custom_track_count) >= 1) {
        for (std::uint64_t track_index = 0; track_index != static_cast<std::uint32_t>(custom_track_count); ++track_index) {
            auto* const track = coaster->custom_track_at(static_cast<std::int32_t>(track_index));
            if (track->closed_circuit) {
                continue;
            }
            auto const last_index = static_cast<std::int32_t>(track->vertices.size()) - 1;
            if (last_index < 0) {
                continue;
            }
            NLVertex* first = nullptr;
            std::int32_t first_index = NO_INDEX;
            NLVertex* last = nullptr;
            std::int32_t last_vertex_index = NO_INDEX;
            if (track->previous_special_track == nullptr) {
                first_index = 0;
                first = track->vertex(0);
            }
            if (track->next_special_track == nullptr) {
                last_vertex_index = last_index;
                last = track->vertex(last_index);
            }
            auto consider = [&](NLVertex* vertex, std::int32_t vertex_index) {
                VertexCandidate candidate;
                if (!project_candidate(edit_view, engine::narrowed(vertex->position), query, candidate)) {
                    return;
                }
                if (!(candidate.squared_distance < best_squared_distance)) {
                    return;
                }
                best_vertex = vertex_index;
                search.start = candidate.position;
                best_squared_distance = candidate.squared_distance;
                best_track = static_cast<std::int32_t>(track_index);
            };
            if (first != nullptr) {
                consider(first, first_index);
            }
            if (last != nullptr) {
                consider(last, last_vertex_index);
            }
        }
    }
    auto const special_track_count = coaster->special_tracks.size();
    if (static_cast<std::int32_t>(special_track_count) >= 1) {
        for (std::uint64_t special_index = 0; special_index != static_cast<std::uint32_t>(special_track_count); ++special_index) {
            auto* const special_track = coaster->special_track_at_index(static_cast<std::int32_t>(special_index));
            auto const previous_count = static_cast<std::int32_t>(special_track->previous_connections.size());
            auto consider = [&](engine::Vector3<double> const& position, std::int32_t connection_index) {
                VertexCandidate candidate;
                if (!project_candidate(edit_view, engine::narrowed(position), query, candidate)) {
                    return;
                }
                if (!(candidate.squared_distance < best_squared_distance)) {
                    return;
                }
                special_best = true;
                best_vertex = connection_index;
                search.start = candidate.position;
                best_squared_distance = candidate.squared_distance;
                best_track = static_cast<std::int32_t>(special_index);
            };
            if (previous_count >= 1) {
                for (std::uint64_t index = 0; index != static_cast<std::uint32_t>(previous_count); ++index) {
                    auto const& connection = checked_connection(special_track->previous_connections, index);
                    if (connection.track != nullptr || !connection.special_lane) {
                        continue;
                    }
                    consider(special_track->previous_connection_position(static_cast<std::int32_t>(index)), static_cast<std::int32_t>(index));
                }
            }
            auto const next_count = static_cast<std::int32_t>(special_track->next_connections.size());
            if (next_count >= 1) {
                for (std::uint64_t index = 0; index != static_cast<std::uint32_t>(next_count); ++index) {
                    auto const& connection = checked_connection(special_track->next_connections, index);
                    if (connection.track != nullptr || !connection.special_lane) {
                        continue;
                    }
                    consider(special_track->next_connection_position(static_cast<std::int32_t>(index)),
                             static_cast<std::int32_t>(index) + static_cast<std::int32_t>(special_track->previous_connections.size()));
                }
            }
        }
    }
    search.vertex_index = best_vertex;
    search.track_index = best_track;
    search.special_track = special_best;
}

void Editor::search_nearest_segment(EditView* edit_view, engine::Vector3<float> const& query, VertexSearch& search) {
    double best_distance = FLT_MAX;
    std::int32_t best_start = NO_INDEX;
    std::int32_t best_end = NO_INDEX;
    std::int32_t best_track = NO_INDEX;
    auto const custom_track_count = static_cast<std::int32_t>(coaster->custom_tracks.size());
    for (std::uint64_t track_index = 0; track_index != static_cast<std::uint32_t>(custom_track_count); ++track_index) {
        auto* const track = coaster->custom_track_at(static_cast<std::int32_t>(track_index));
        auto const vertex_count = static_cast<std::int32_t>(track->vertices.size());
        if (vertex_count < 1) {
            continue;
        }
        for (std::uint64_t start_index = 0; start_index != static_cast<std::uint32_t>(vertex_count); ++start_index) {
            std::int32_t end_index = static_cast<std::int32_t>(start_index) + 1;
            if (static_cast<std::int32_t>(start_index) == vertex_count - 1) {
                if (!track->closed_circuit) {
                    break;
                }
                end_index = 0;
            }
            auto const start = engine::narrowed(track->vertex(static_cast<std::int32_t>(start_index))->position);
            auto const end = engine::narrowed(track->vertex(end_index)->position);
            auto projected_start = start;
            auto projected_end = end;
            if (!edit_view->active_view->project_to_near_plane(projected_start)) {
                continue;
            }
            if (!edit_view->active_view->project_to_near_plane(projected_end)) {
                continue;
            }
            auto const direction = projected_end - projected_start;
            float parameter;
            auto const distance = engine::squared_distance_to_segment(query, projected_start, direction, parameter);
            if (!(best_distance > static_cast<double>(distance))) {
                continue;
            }
            search.start = start;
            search.projected_start = projected_start;
            search.projected_end = projected_end;
            search.end_squared_distance = engine::squared_distance(projected_end, query);
            search.end = end;
            best_end = end_index;
            best_start = static_cast<std::int32_t>(start_index);
            best_distance = static_cast<double>(distance);
            best_track = static_cast<std::int32_t>(track_index);
        }
    }
    search.vertex_index = best_start;
    search.track_index = best_track;
    search.second_vertex_index = best_end;
    search.segment_track_index = best_track;
    search.special_track = false;
}

void Editor::show_vertex_preview(engine::Vector3<float> const* start, engine::Vector3<float> const* end, bool single_line,
                                   engine::Vector3<float> const* hint, EditView* edit_view, engine::gui::Point const* point) {
    auto const pick_mode = PickPositionMode::snap;
    auto const pick = pick_editor_position(park.get(), edit_view, &pick_mode, hint, static_cast<float>(point->x), static_cast<float>(point->y), 0.0f);
    if (pick.hit == 0) {
        return;
    }
    second_buffer_corner = pick.position;
    auto* const object = obtain_hover_edit_object(this);
    object->reset();
    object->set_color(0xffffffffU);
    object->add_line(start, &second_buffer_corner);
    if (!single_line) {
        object->add_line(end, &second_buffer_corner);
    }
    object->finish();
    obtain_views()->refresh_views();
    redraw_pending = 1;
    vertex_preview_shown = true;
}

void Editor::update_vertex_preview(EditView* edit_view, engine::gui::Point const* point, bool uses_free_ends) {
    engine::Vector3<float> origin;
    engine::Vector3<float> direction;
    auto const ray_found = edit_view->pick_ray(static_cast<float>(point->x), static_cast<float>(point->y), origin, direction);
    if (!ray_found) {
        return;
    }
    auto query = origin + direction;
    if (!edit_view->active_view->project_to_near_plane(query)) {
        return;
    }
    VertexSearch search;
    if (uses_free_ends) {
        search_free_ends(edit_view, query, search);
    } else {
        if (static_cast<std::int32_t>(coaster->custom_tracks.size()) <= 0) {
            return;
        }
        search_nearest_segment(edit_view, query, search);
    }
    if (search.vertex_index == NO_INDEX) {
        return;
    }
    vertex_tool_track_index = search.track_index;
    vertex_tool_special_track_hovered = search.special_track;
    if (search.special_track) {
        vertex_tool_vertex_index = search.vertex_index;
    }
    auto kept_second_index = NO_INDEX;
    if (search.second_vertex_index != NO_INDEX && search.segment_track_index == search.track_index) {
        auto const difference = search.second_vertex_index - search.vertex_index;
        auto const distance = difference < 0 ? -difference : difference;
        auto keeps_segment = false;
        if (static_cast<std::uint32_t>(distance) >= 2) {
            auto* const track = coaster->custom_track_at(search.track_index);
            if (track->closed_circuit) {
                auto const last_index = static_cast<std::int32_t>(track->vertices.size()) - 1;
                keeps_segment = (search.second_vertex_index == last_index && search.vertex_index == 0) ||
                                (search.second_vertex_index == 0 && search.vertex_index == last_index);
            }
        } else {
            auto const length = engine::Vector3<float>{.x = search.projected_start.x - search.projected_end.x,
                                                     .y = search.projected_start.y - search.projected_end.y,
                                                     .z = search.projected_start.z - search.projected_end.z};
            auto const segment_length = std::sqrt(length.x * length.x + length.y * length.y + length.z * length.z);
            auto const end_distance = std::sqrt(search.end_squared_distance);
            keeps_segment = !(end_distance > segment_length * 1.3f);
        }
        if (keeps_segment) {
            kept_second_index = search.second_vertex_index;
        }
    }
    auto preview_start = search.start;
    auto single_line = true;
    if (search.special_track) {
        if (kept_second_index != NO_INDEX) {
            single_line = false;
        }
    } else if (kept_second_index == NO_INDEX) {
        auto* const track = coaster->custom_track_at(search.track_index);
        auto const vertex_count = static_cast<std::int32_t>(track->vertices.size());
        if (search.vertex_index == 0) {
            vertex_tool_vertex_index = vertex_count == 1 ? 1 : 0;
            if (track->previous_special_track != nullptr) {
                return;
            }
        } else {
            vertex_tool_vertex_index = search.vertex_index + 1;
            if (search.vertex_index != vertex_count - 1) {
                return;
            }
            if (track->next_special_track != nullptr) {
                return;
            }
        }
    } else {
        auto const larger = search.vertex_index > kept_second_index ? search.vertex_index : kept_second_index;
        auto const difference = search.vertex_index - kept_second_index;
        auto const distance = difference < 0 ? -difference : difference;
        vertex_tool_vertex_index = larger + (static_cast<std::uint32_t>(distance) > 1 ? 1 : 0);
        single_line = false;
    }
    if (!single_line) {
        preview_start = {.x = (search.end.x + search.start.x) * ONE_HALF,
                         .y = (search.end.y + search.start.y) * ONE_HALF,
                         .z = (search.end.z + search.start.z) * ONE_HALF};
    }
    auto const start = search.start;
    auto const hint = preview_start;
    show_vertex_preview(&start, &search.end, single_line, &hint, edit_view, point);
}

void Editor::vertex_tool_moved(EditView* edit_view, engine::gui::Point const* point, EditorToolMode mode) {
    vertex_preview_shown = false;
    auto const option_pressed = engine::is_key_pressed(engine::KeyCode::alt);
    auto const not_inserting = mode != EditorToolMode::insert_vertex;
    if (mode != EditorToolMode::start_vertex && !option_pressed && coaster != nullptr && (edit_view->shortcut_mask & vertices_shown_flag) != 0) {
        update_vertex_preview(edit_view, point, not_inserting || option_pressed);
    }
    if (!vertex_preview_shown) {
        auto const pick_mode = PickPositionMode::snap;
        auto const pick = pick_editor_position(park.get(), edit_view, &pick_mode, &pick_hint, static_cast<float>(point->x),
                                               static_cast<float>(point->y), 0.0f);
        if (pick.hit != 0) {
            second_buffer_corner = pick.position;
        }
    }
    update_mode_hint(every_mode_hint, ~0ull, false, nullptr, false, nullptr, false, nullptr);
    refresh_panels();
}

namespace {
using engine::gui::GUIObject;

using engine::gui::ObjectEventData;

using engine::gui::PopUpMenu;
}

void Editor::finish_view_change(EditView* view) {
    view->invalidate_content();
    redraw_pending = 1;
    refresh_panels();
}

void Editor::set_other_views_value(EditView* edited, engine::IntrusivePointer<engine::gui::TextFieldView> EditView::*field, double value) {
    for (auto const& other : views->views) {
        if (other.get() == edited) {
            continue;
        }
        auto* const target = (other.get()->*field).get();
        if (target != nullptr) {
            target->set_numeric_value(value);
        }
    }
}

namespace {
struct DisplayToggle {
    engine::gui::AddedMenuItem entry;
    bool* shown = nullptr;
};
}

void Editor::show_display_menu(EditView* view) {
    auto& options = view->draw_options;
    auto const* const active = view->active_view;
    auto const orthogonal = active->orthogonal;
    auto const terrain_toggle_allowed = active->terrain_toggle_allowed;
    auto const terrain_always_drawn = active->terrain_always_drawn;
    engine::gui::Point position;
    auto const button_height = view->display_button->rect.height;
    engine::gui::Point const below_button = {.x = 0, .y = static_cast<std::int32_t>(engine::gui::scale() + static_cast<float>(button_height))};
    view->display_button->view_to_screen(&below_button, &position);
    std::string const saved_hint = hint_text;
    hint_text.assign("Hold down Option to select single item only");
    update_mode_hint(every_mode_hint, ~0ull, false, nullptr, false, nullptr, false, nullptr);
    auto menu = engine::gui::create_menu_item_menu();
    auto const grid = menu->add_text_item("Draw Grid");
    auto const control_polygon = menu->add_text_item("Draw Control Polygon");
    auto const wireframe_track = menu->add_text_item("Draw Wireframe Track");
    auto const vertices = menu->add_text_item("Draw Vertices");
    auto const roll_points = menu->add_text_item("Draw Roll Points");
    auto const separators = menu->add_text_item("Draw Separators");
    auto const additional = menu->add_text_item("Draw Additional Points");
    auto const overlay = menu->add_text_item("Draw Overlay");
    auto const terrain = menu->add_text_item("Draw Terrain");
    auto const scenery = menu->add_text_item("Draw Scenery");
    auto const supports = menu->add_text_item("Draw Supports");
    auto const support_nodes = menu->add_text_item("Draw Support Nodes");
    auto const paths = menu->add_text_item("Draw Paths");
    menu->add_separator();
    auto const all = menu->add_text_item("Draw All");
    auto const none = menu->add_text_item("Draw None");
    auto grid_state = view->view_mode.grid;
    auto terrain_state = options.terrain;
    auto const refresh_checks = [&] {
        grid.item->as_gui_object()->set_enabled(orthogonal);
        grid.item->checked = grid_state && orthogonal;
        control_polygon.item->checked = options.control_polygon;
        wireframe_track.item->checked = options.wireframe_track;
        vertices.item->checked = options.vertices;
        roll_points.item->checked = options.roll_points;
        separators.item->checked = options.separators;
        additional.item->checked = options.additional;
        overlay.item->checked = options.overlay;
        terrain.item->as_gui_object()->set_enabled(terrain_toggle_allowed);
        terrain.item->checked = terrain_toggle_allowed ? terrain_state : terrain_always_drawn;
        scenery.item->checked = options.scenery;
        supports.item->checked = options.supports;
        support_nodes.item->as_gui_object()->set_enabled(options.supports);
        support_nodes.item->checked = options.supports && options.support_nodes;
        paths.item->checked = options.spaths;
    };
    refresh_checks();
    std::array const toggles = {
        DisplayToggle{.entry = control_polygon, .shown = &options.control_polygon},
        DisplayToggle{.entry = grid, .shown = &grid_state},
        DisplayToggle{.entry = wireframe_track, .shown = &options.wireframe_track},
        DisplayToggle{.entry = vertices, .shown = &options.vertices},
        DisplayToggle{.entry = roll_points, .shown = &options.roll_points},
        DisplayToggle{.entry = separators, .shown = &options.separators},
        DisplayToggle{.entry = additional, .shown = &options.additional},
        DisplayToggle{.entry = overlay, .shown = &options.overlay},
        DisplayToggle{.entry = terrain, .shown = &terrain_state},
        DisplayToggle{.entry = scenery, .shown = &options.scenery},
        DisplayToggle{.entry = supports, .shown = &options.supports},
        DisplayToggle{.entry = support_nodes, .shown = &options.support_nodes},
        DisplayToggle{.entry = paths, .shown = &options.spaths},
    };
    auto const show_all = [&](bool shown) {
        for (auto const& toggle : toggles) {
            *toggle.shown = shown;
        }
    };
    engine::gui::PopUpMenu pop_up(menu.get(), nullptr, {.focused = true});
    pop_up.stays_open = true;
    pop_up.item_activated = [&](std::int32_t index, engine::gui::MenuItem*) {
        if (engine::is_key_pressed(engine::KeyCode::alt)) {
            show_all(false);
        }
        auto const is_entry = [index](engine::gui::AddedMenuItem const& entry) { return static_cast<std::int32_t>(entry.index) == index; };
        auto const toggled = std::ranges::find_if(toggles, [&](DisplayToggle const& toggle) { return is_entry(toggle.entry); });
        if (toggled != toggles.end()) {
            *toggled->shown = !*toggled->shown;
        } else if (is_entry(all)) {
            show_all(true);
        } else if (is_entry(none)) {
            show_all(false);
        }
        refresh_checks();
        if (orthogonal) {
            view->view_mode.grid = grid_state;
        }
        if (terrain_toggle_allowed) {
            options.terrain = terrain_state;
        }
        auto const previous_mask = view->shortcut_mask;
        view->update_layer_mask();
        hide_unshown_layers(view, previous_mask);
        refresh_view_pending = true;
        refresh_second_pending = true;
        refresh_first_pending = true;
        refresh_third_pending = true;
        view->invalidate_content();
        redraw_pending = 1;
    };
    pop_up.show(1, &position);
    hint_text = saved_hint;
    update_mode_hint(every_mode_hint, ~0ull, false, nullptr, false, nullptr, false, nullptr);
    refresh_panels();
}

bool Editor::handle_view_event(GUIObject* source, ObjectEventData const* data) {
    if (input_blocked()) {
        return false;
    }
    switch (static_cast<engine::gui::ViewEvent>(data->type)) {
    case engine::gui::ViewEvent::combo_selection_changed:
        return handle_view_selection(source, data);
    case engine::gui::ViewEvent::numeric_value_changed:
        return handle_view_number(source, data);
    case engine::gui::ViewEvent::pressed:
        return handle_view_pressed(source);
    default:
        return false;
    }
}

namespace {
constexpr std::int32_t option_key = 0x81;

constexpr std::int32_t NUDGE_KEY_COUNT = 6;

constexpr std::int32_t FIRST_SCAN_CODE = 0x21;

constexpr std::int32_t SCAN_CODE_COUNT = 0x3f;

enum class EngineScanCode {
    w = 33,
    a = 46,
    s = 47,
    d = 48,
    keypad_1 = 87,
    keypad_3 = 89,
    keypad_5 = 91,
    keypad_7 = 93,
    keypad_9 = 95,
    keypad_period = 96,
};

constexpr std::int32_t pressed_action = 1;

EditorViewType toggled_view_mode(EditorViewType mode) {
    switch (mode) {
    case EditorViewType::front:
        return EditorViewType::back;
    case EditorViewType::back:
        return EditorViewType::front;
    case EditorViewType::left:
        return EditorViewType::right;
    case EditorViewType::right:
        return EditorViewType::left;
    case EditorViewType::perspective:
        return EditorViewType::track;
    default:
        return EditorViewType::perspective;
    }
}

float movement_value(bool pressed, float value) {
    return pressed ? value : 0.0f;
}
}

void Editor::configure_view_mode(EditView* edit_view, EditorViewType mode_value) {
    EditorViewMode mode = edit_view->view_mode;
    mode.mode = mode_value;
    configure_view(edit_view->index, 0, &mode, &edit_view->draw_options, 0);
}

void Editor::center_view_on_selection(EditView* edit_view) {
    AveragePositionSelectedPickObjectIterator iterator;
    if (park != nullptr) {
        park->apply_visitor(PickVisitMode::every_pick, &iterator);
    }
    if (iterator.count == 0) {
        return;
    }
    iterator.finish();
    engine::Vector3<float> const center = {.x = static_cast<float>(iterator.position.x),
                                           .y = static_cast<float>(iterator.position.y),
                                           .z = static_cast<float>(iterator.position.z)};
    engine::Vector3<float> direction;
    engine::Vector3<float> up = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
    switch (edit_view->view_mode.mode) {
    case EditorViewType::top:
        direction = {.x = 0.0f, .y = -1.0f, .z = 0.0f};
        up = {.x = 0.0f, .y = 0.0f, .z = -1.0f};
        break;
    case EditorViewType::front:
        direction = {.x = 0.0f, .y = 0.0f, .z = -1.0f};
        break;
    case EditorViewType::back:
        direction = {.x = 0.0f, .y = 0.0f, .z = 1.0f};
        break;
    case EditorViewType::left:
        direction = {.x = 1.0f, .y = 0.0f, .z = 0.0f};
        break;
    case EditorViewType::right:
        direction = {.x = -1.0f, .y = 0.0f, .z = 0.0f};
        break;
    case EditorViewType::perspective:
    case EditorViewType::track:
        return;
    }
    edit_view->active_view->place_camera(&center, &direction, &up);
    edit_view->refresh_layout();
    edit_view->invalidate_content();
    redraw_pending = 1;
    refresh_panels();
}

bool Editor::view_key_down(EditView* edit_view, std::int32_t key, std::int32_t scan_code, std::int32_t action, engine::gui::Point const* point) {
    if (input_blocked()) {
        return false;
    }
    remember_edit_view(edit_view);
    auto const pressed = action != 0;
    auto const tool_mode = this->tool_mode;
    bool selection_handled = false;
    bool handled = false;
    if (tool_mode == EditorToolMode::add_vertex || tool_mode == EditorToolMode::insert_vertex) {
        if (key == option_key) {
            vertex_tool_moved(edit_view, point, tool_mode);
            handled = true;
        }
    } else if (tool_mode == EditorToolMode::select_modify) {
        QuerySingleSelectedPickObjectIterator iterator;
        auto* const park = this->park.get();
        if (park != nullptr) {
            park->apply_visitor(PickVisitMode::every_pick, &iterator);
            if (iterator.object != nullptr || iterator.several != 0) {
                auto distance = settings_instance()->snap_distance;
                if (distance < 0.00099) {
                    distance = 0.1;
                }
                if (engine::is_key_pressed(engine::KeyCode::shift)) {
                    distance = distance * 10.0;
                } else if (engine::is_key_pressed(engine::System::shortcut_modifier_key())) {
                    distance = distance / 10.0;
                }
                auto const nudge_index = static_cast<std::uint32_t>(key - 0x83);
                selection_handled = true;
                if (nudge_index < static_cast<std::uint32_t>(NUDGE_KEY_COUNT)) {
                    handled = true;
                    if (pressed) {
                        engine::Vector3<float> direction;
                        switch (nudge_index) {
                        case 0:
                            direction = {.x = 0.0f, .y = 0.0f, .z = 1.0f};
                            distance = -distance;
                            break;
                        case 1:
                            direction = {.x = 0.0f, .y = 0.0f, .z = 1.0f};
                            break;
                        case 2:
                            direction = {.x = 1.0f, .y = 0.0f, .z = 0.0f};
                            distance = -distance;
                            break;
                        case 3:
                            direction = {.x = 1.0f, .y = 0.0f, .z = 0.0f};
                            break;
                        case 4:
                            direction = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
                            break;
                        default:
                            direction = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
                            distance = -distance;
                            break;
                        }
                        move_selected_pick_objects(&direction, static_cast<float>(distance));
                    }
                }
            }
        }
    }
    auto const scan_index = static_cast<std::uint32_t>(scan_code - FIRST_SCAN_CODE);
    if (scan_index < static_cast<std::uint32_t>(SCAN_CODE_COUNT)) {
        switch (static_cast<EngineScanCode>(scan_code)) {
        case EngineScanCode::keypad_1:
            if (action == pressed_action) {
                handled = true;
                configure_view_mode(edit_view, EditorViewType::front);
            }
            break;
        case EngineScanCode::keypad_3:
            if (action == pressed_action) {
                configure_view_mode(edit_view, EditorViewType::right);
                handled = true;
            }
            break;
        case EngineScanCode::keypad_5:
            if (action == pressed_action) {
                configure_view_mode(edit_view, EditorViewType::perspective);
                handled = true;
            }
            break;
        case EngineScanCode::keypad_7:
            if (action == pressed_action) {
                configure_view_mode(edit_view, EditorViewType::top);
                handled = true;
            }
            break;
        case EngineScanCode::keypad_9:
            if (action == pressed_action) {
                auto const current_mode = edit_view->view_mode.mode;
                if (current_mode >= EditorViewType::front && current_mode <= EditorViewType::track) {
                    configure_view_mode(edit_view, toggled_view_mode(current_mode));
                }
                handled = true;
            }
            break;
        case EngineScanCode::keypad_period:
            if (action == pressed_action) {
                center_view_on_selection(edit_view);
                handled = true;
            }
            break;
        default:
            break;
        }
    }
    auto const axis = [](EngineScanCode negative, EngineScanCode positive) {
        auto const negative_pressed = engine::is_scan_code_pressed(static_cast<std::int32_t>(negative));
        auto const positive_pressed = engine::is_scan_code_pressed(static_cast<std::int32_t>(positive));
        if (negative_pressed) {
            return positive_pressed ? 0.0f : -1.0f;
        }
        return positive_pressed ? 1.0f : 0.0f;
    };
    stick_view_movement = false;
    view_movement_input().x = axis(EngineScanCode::a, EngineScanCode::d);
    view_movement_input().z = axis(EngineScanCode::w, EngineScanCode::s);
    switch (key) {
    case 0x80:
        slow_view_movement = pressed;
        break;
    case option_key:
        alternate_view_movement = pressed;
        break;
    case 0x82:
        fast_view_movement = pressed;
        break;
    case 0x87:
        if (!selection_handled) {
            view_movement_input().y = movement_value(pressed, 1.0f);
        }
        break;
    case 0x88:
        if (!selection_handled) {
            view_movement_input().y = movement_value(pressed, -1.0f);
        }
        break;
    case static_cast<std::int32_t>(engine::KeyCode::home):
        if (action == pressed_action && edit_view->reset_view()) {
            handled = true;
        }
        break;
    default:
        break;
    }
    return handled;
}

namespace {
constexpr std::int32_t primary_button = 1;

constexpr std::int32_t secondary_button = 2;

constexpr std::int32_t tertiary_button = 3;

void assign_edit_view_reference(engine::IntrusivePointer<EditView>& slot, EditView* view) {
    if (slot.get() == view) {
        return;
    }
    slot = engine::IntrusivePointer<EditView>::retained(view);
}
}

bool Editor::clear_path_selection_on_right_button(std::int32_t action) {
    if (park == nullptr || action == 0) {
        return false;
    }
    auto* const paths = park->path_collection();
    if (paths->selection_step < PathSelectionStep::ended) {
        return false;
    }
    paths->clear_selection();
    refresh_third_pending = true;
    obtain_views()->refresh_views();
    redraw_pending = 1;
    refresh_panels();
    return true;
}

void Editor::remember_edit_view(EditView* edit_view) {
    if (active_edit_view.get() == &engine::reference_counted_part(*edit_view)) {
        return;
    }
    active_edit_view = engine::IntrusivePointer<engine::RefObject>::retained(&engine::reference_counted_part(*edit_view));
}

bool Editor::view_mouse_wheel(engine::gui::WheelMotion const* motion) {
    auto const stepped = [motion](std::int32_t value) {
        if (motion->delta.y > 0.0f) {
            return value + 1;
        }
        if (motion->delta.y < 0.0f) {
            return value - 1;
        }
        return value;
    };
    auto const path_mode = tool_mode == EditorToolMode::add_path || tool_mode == EditorToolMode::bulldoze || tool_mode == EditorToolMode::change_path ||
                           tool_mode == EditorToolMode::sample_path;
    if (path_mode) {
        if (!engine::is_key_pressed(engine::System::shortcut_modifier_key())) {
            return false;
        }
        auto index = -1;
        if (paths_window != nullptr && unit_system() != nullptr && paths_window->get_view_integer("edit.path.width.slider", &index)) {
            auto const last_index = PathTextureSelection::width_option_count(unit_system()->is_imperial()) - 1;
            if (auto const width_index = std::clamp(stepped(index), 0, last_index); width_index != index) {
                paths_window->set_view_integer("edit.path.width.slider", width_index);
            }
        }
        return true;
    }
    auto const terrain_mode = tool_mode == EditorToolMode::set_terrain_markers || tool_mode == EditorToolMode::modify_terrain_markers ||
                              tool_mode == EditorToolMode::paint_terrain_layer || tool_mode == EditorToolMode::erase_terrain_layer;
    if (!terrain_mode) {
        return false;
    }
    if (engine::is_key_pressed(engine::System::shortcut_modifier_key())) {
        auto const influence_size = std::clamp(stepped(terrain_influence_size), 1, 50);
        if (influence_size != terrain_influence_size) {
            terrain_influence_size = influence_size;
            if (terrain_window != nullptr) {
                terrain_window->set_view_integer("edit.terrain.markerarea.slider", influence_size);
            }
            obtain_views()->refresh_views();
            redraw_pending = 1;
            refresh_panels();
        }
        return true;
    }
    if (!engine::is_key_pressed(engine::KeyCode::shift)) {
        return false;
    }
    if (tool_mode != EditorToolMode::paint_terrain_layer && tool_mode != EditorToolMode::erase_terrain_layer) {
        return false;
    }
    auto const intensity = std::clamp(stepped(terrain_intensity), 1, 15);
    if (intensity != terrain_intensity) {
        terrain_intensity = intensity;
        if (terrain_window != nullptr) {
            terrain_window->set_view_integer("edit.terrain.intensity.slider", intensity);
        }
    }
    return true;
}

bool Editor::view_mouse_button(EditView* edit_view, std::int32_t button, std::int32_t action, engine::gui::Point const* point,
                                 std::uint8_t const* modifiers) {
    if (input_blocked()) {
        return false;
    }
    if (button == secondary_button && path_selection_cleared_by_right_button && (action & 1) == 0) {
        path_selection_cleared_by_right_button = false;
        return true;
    }
    remember_edit_view(edit_view);
    if (button == tertiary_button) {
        if (action != 0) {
            open_tool_menu();
        }
        return false;
    }
    if (button == secondary_button) {
        if (!cursor_hidden() && tool_mode == EditorToolMode::add_path && action != 0) {
            if (clear_path_selection_on_right_button(action)) {
                path_selection_cleared_by_right_button = true;
                return true;
            }
        }
        if (mouse_look_camera == nullptr && action != 0 && !edit_view->active_view->orthogonal) {
            auto* const camera = dynamic_cast<PerspectiveCommonView*>(edit_view->active_view);
            set_cursor_hidden(true);
            mouse_look_camera = camera;
            assign_edit_view_reference(mouse_look_view, edit_view);
            refresh_menu_pending = true;
            refresh_panels();
            mouse_look_flag = false;
            return false;
        }
        if ((action & 1) != 0) {
            return false;
        }
        if (!edit_view->active_view->orthogonal) {
            return false;
        }
        open_tool_menu();
        return false;
    }
    if (button != primary_button) {
        return false;
    }
    if (mouse_look_camera != nullptr) {
        return false;
    }
    switch (tool_mode) {
    case EditorToolMode::select_modify:
        return select_modify_tool_button(edit_view, point, action);
    case EditorToolMode::rotate:
        rotate_tool_button(edit_view, point, action);
        return true;
    case EditorToolMode::set_terrain_markers:
        terrain_markers_tool(edit_view, point, action, true);
        return true;
    case EditorToolMode::modify_terrain_markers:
        modify_terrain_markers_tool_button(edit_view, point, action);
        return true;
    case EditorToolMode::paint_terrain_layer:
        paint_terrain_layer_tool(edit_view, point, action, false);
        return true;
    case EditorToolMode::erase_terrain_layer:
        paint_terrain_layer_tool(edit_view, point, action, true);
        return true;
    case EditorToolMode::add_scenery: {
        std::uint8_t const copied_modifiers = *modifiers;
        add_scenery_tool_button(edit_view, point, action, &copied_modifiers);
        return true;
    }
    case EditorToolMode::start_vertex: {
        std::uint8_t const copied_modifiers = *modifiers;
        vertex_tool_button(edit_view, point, action, &copied_modifiers, EditorToolMode::start_vertex);
        return true;
    }
    case EditorToolMode::add_vertex: {
        std::uint8_t const copied_modifiers = *modifiers;
        vertex_tool_button(edit_view, point, action, &copied_modifiers, EditorToolMode::add_vertex);
        return true;
    }
    case EditorToolMode::insert_vertex: {
        std::uint8_t const copied_modifiers = *modifiers;
        vertex_tool_button(edit_view, point, action, &copied_modifiers, EditorToolMode::insert_vertex);
        return true;
    }
    case EditorToolMode::add_roll:
        add_roll_tool_button(edit_view, point, action);
        return true;
    case EditorToolMode::add_sec_type_separator:
        add_sec_type_separator_tool_button(edit_view, point, action);
        return true;
    case EditorToolMode::add_seg_style_separator:
        add_seg_style_separator_tool_button(edit_view, point, action);
        return true;
    case EditorToolMode::add_four_dimensional_parameter:
        add_four_dimensional_parameter_tool_button(edit_view, point, action);
        return true;
    case EditorToolMode::add_track_trigger:
        add_track_trigger_tool_button(edit_view, point, action);
        return true;
    case EditorToolMode::add_special_track:
        add_special_track_tool_button(edit_view, point, action);
        return true;
    case EditorToolMode::add_free_node:
        add_free_node_tool_button(edit_view, point, action);
        return true;
    case EditorToolMode::add_rail_node:
        add_rail_node_tool_button(edit_view, point, action);
        return true;
    case EditorToolMode::add_footer:
        add_footer_tool_button(edit_view, point, action);
        return true;
    case EditorToolMode::add_beam_node:
        add_support_node_tool_button(edit_view, point, action, modifiers, BeamNodeType::standard_node);
        return true;
    case EditorToolMode::add_flange:
        add_support_node_tool_button(edit_view, point, action, modifiers, BeamNodeType::flange);
        return true;
    case EditorToolMode::add_beam:
        add_beam_tool_button(edit_view, point, action);
        return true;
    case EditorToolMode::add_support_prefab:
        add_support_prefab_tool_button(edit_view, point, action, modifiers, 0);
        return true;
    case EditorToolMode::click_paste:
        add_support_prefab_tool_button(edit_view, point, action, modifiers, 1);
        return true;
    case EditorToolMode::add_path:
        add_path_tool_button(edit_view, point, action);
        return true;
    case EditorToolMode::bulldoze:
    case EditorToolMode::change_path:
    case EditorToolMode::sample_path:
        path_tool_button(edit_view, point, action);
        return true;
    case EditorToolMode::element_editing:
    default:
        return false;
    }
}

void Editor::view_mouse_moved(EditView* edit_view, engine::gui::Point const* point) {
    if (input_blocked()) {
        return;
    }
    remember_edit_view(edit_view);
    if (mouse_look_camera != nullptr) {
        return;
    }
    auto const option_pressed = engine::is_key_pressed(engine::KeyCode::alt);
    engine::gui::GuiPointerState pointer;
    pointer.read();
    auto const pressed = pointer.primary_pressed;
    switch (tool_mode) {
    case EditorToolMode::select_modify:
        select_modify_tool_moved(edit_view, point, pressed, engine::is_key_pressed(engine::KeyCode::shift),
                                 engine::is_key_pressed(engine::System::shortcut_modifier_key()));
        return;
    case EditorToolMode::rotate:
        rotate_tool_moved(edit_view, point, pressed);
        return;
    case EditorToolMode::set_terrain_markers:
        if (!pressed) {
            return;
        }
        terrain_markers_tool(edit_view, point, 1, false);
        return;
    case EditorToolMode::modify_terrain_markers:
        if (pressed) {
            modify_terrain_markers_tool_moved(edit_view, point, option_pressed);
            return;
        }
        paint_terrain_layer_tool_moved(edit_view, point);
        return;
    case EditorToolMode::paint_terrain_layer:
    case EditorToolMode::erase_terrain_layer:
        if (pressed) {
            paint_terrain_layer_tool(edit_view, point, 1, tool_mode == EditorToolMode::erase_terrain_layer);
        }
        paint_terrain_layer_tool_moved(edit_view, point);
        return;
    case EditorToolMode::start_vertex:
        vertex_tool_moved(edit_view, point, EditorToolMode::start_vertex);
        return;
    case EditorToolMode::add_vertex:
        vertex_tool_moved(edit_view, point, EditorToolMode::add_vertex);
        return;
    case EditorToolMode::insert_vertex:
        vertex_tool_moved(edit_view, point, EditorToolMode::insert_vertex);
        return;
    case EditorToolMode::add_beam:
        add_beam_tool_moved(edit_view, point, pressed != 0);
        return;
    case EditorToolMode::add_path:
        add_path_tool_moved(edit_view, point);
        return;
    default:
        return;
    }
}

namespace {
constexpr std::size_t FIRST_GIZMO_OBJECT_INDEX = 0;

constexpr std::size_t SECOND_GIZMO_OBJECT_INDEX = 1;
}

bool Editor::handle_hovered(engine::Entity const* entity, std::initializer_list<std::int64_t> handles) const {
    if (hovered_pick_object != entity) {
        return false;
    }
    for (auto const handle : handles) {
        if (hovered_pick_index == handle) {
            return true;
        }
    }
    return false;
}

namespace {
void finish_group(EditObjectGroup const& group) {
    for (auto index = group.first_index; index < group.end_index; ++index) {
        group.objects[static_cast<std::size_t>(index)]->finish();
    }
}
}

void Editor::draw_selection_gizmo(engine::JobState* job, EditObjectGroup& group, std::uint32_t pixel_size) {
    auto* const park = this->park.get();
    std::int32_t selected_count = 0;
    SceneObjectInstance* first_selected = nullptr;
    auto first_box_pending = true;
    engine::AxisAlignedBoundingBox selection_box;
    engine::OrientedBoundingBox bounds;
    for (auto const& entry : park->scene_object_instances) {
        auto* const instance = entry.get();
        if (instance->pick_selected(0) == 0) {
            continue;
        }
        instance->selection_bounds(&bounds);
        auto const locked = has_flag(instance->flags, SceneObjectInstanceFlag::locked);
        if (locked) {
            for (auto index = group.first_index; index < group.end_index; ++index) {
                group.objects[static_cast<std::size_t>(index)]->set_color(0xff0000ff);
            }
        } else {
            for (auto index = group.first_index; index < group.end_index; ++index) {
                group.objects[static_cast<std::size_t>(index)]->set_color(0xffffffff);
            }
            ++selected_count;
            if (first_selected == nullptr) {
                first_selected = instance;
            }
        }
        for (auto index = group.first_index; index < group.end_index; ++index) {
            group.objects[static_cast<std::size_t>(index)]->add_bounds_brackets(&bounds);
        }
        if (locked) {
            continue;
        }
        engine::GraphTools::CornerArray corners;
        bounds.compute_corners(corners);
        engine::GraphTools::VectorGetVertexPosAt<engine::GraphTools::CornerArray> source(&corners);
        engine::AxisAlignedBoundingBox instance_box;
        instance_box.set_from_points(corners.size(), &source);
        if (first_box_pending) {
            first_box_pending = false;
            selection_box = instance_box;
        } else {
            selection_box.merge(instance_box);
        }
    }
    if (selected_count == 0) {
        return;
    }
    engine::Matrix4x3rm<float> custom_frame;
    auto has_custom_frame = false;
    if (auto* const reference = selected_pick_object.get(); reference != nullptr) {
        auto const reference_frame = static_cast<PickObject*>(reference)->pick_frame(selected_pick_index);
        auto const identity = reference_frame.is_identity();
        if (!identity) {
            engine::convert<float, double>(reference_frame, custom_frame);
        }
        has_custom_frame = !identity;
    }
    engine::Entity* entity = nullptr;
    engine::Vector3<float> origin = selection_box.center;
    if (selected_count == 1) {
        auto const flags = first_selected->scene_object->data.flags;
        if ((flags & (scene_object_flags::HIDE_ROTATION | scene_object_flags::ALLOW_ROTATION)) == scene_object_flags::ALLOW_ROTATION) {
            group.draw_rotation_rings(this, job, first_selected, has_custom_frame, custom_frame, pixel_size);
        }
        entity = first_selected;
        if ((first_selected->scene_object->data.flags & scene_object_flags::ALLOW_ROTATION) == 0) {
            origin = first_selected->translation;
        }
    } else if (selected_count >= 2) {
        auto& selection_pick_entity = editor_selection_pick_entity_slot();
        if (selection_pick_entity == nullptr) {
            selection_pick_entity.reset(new SelectMultipleSceneObjectInstancesPickObject);
        }
        entity = selection_pick_entity.get();
    }
    group.draw_move_handles(this, job, entity, first_selected, selected_count, has_custom_frame, custom_frame, origin, pixel_size);
}

void Editor::update_view_panel(engine::JobState* job) {
    auto const scaled = engine::gui::scale() * 50.0f;
    auto const rounding = !(scaled >= 0.0f) ? -0.49999988f : 0.5f;
    if (park == nullptr) {
        if (auto* const first = edit_objects[FIRST_GIZMO_OBJECT_INDEX].get(); first != nullptr) {
            first->release_draw_objects(false);
        }
        if (auto* const second = edit_objects[SECOND_GIZMO_OBJECT_INDEX].get(); second != nullptr) {
            second->release_draw_objects(false);
        }
        return;
    }
    EditObjectGroup group;
    if (auto* const first = obtain_edit_object(FIRST_GIZMO_OBJECT_INDEX); first != nullptr) {
        group.add(first);
    }
    if (auto* const second = obtain_edit_object(SECOND_GIZMO_OBJECT_INDEX); second != nullptr) {
        group.add(second);
    }
    auto const has_objects = group.count > 0;
    if (has_objects) {
        for (std::int32_t index = 0; index < group.count; ++index) {
            group.objects[static_cast<std::size_t>(index)]->reset();
        }
    }
    group.objects[0]->variant_mask = static_cast<std::uint32_t>(EditHandleFrame::global);
    group.objects[1]->variant_mask = static_cast<std::uint32_t>(EditHandleFrame::local);
    group.first_index = 0;
    group.end_index = group.count;
    if (has_objects) {
        for (std::int32_t index = 0; index < group.count; ++index) {
            group.objects[static_cast<std::size_t>(index)]->set_light(&GROUP_LIGHT_DIRECTION, 0xffffffff, 0xffffffff, 0xff939393);
        }
    }
    auto const pixel_size = static_cast<std::uint32_t>(static_cast<std::int32_t>(scaled + rounding));
    if (!park->scene_object_instances.empty()) {
        draw_selection_gizmo(job, group, pixel_size);
    }
    finish_group(group);
}

namespace {
constexpr auto selection_vertex_flags = engine::DynamicVertexFlag::position | engine::DynamicVertexFlag::packed_color;
}

void Editor::render_selection_rectangle(engine::RendererContext* context, EditView* edit_view) {
    if (tool_mode != EditorToolMode::select_modify) {
        return;
    }
    auto const* const rectangle = &selection_rectangle;
    if (rectangle->view == nullptr || rectangle->view != edit_view) {
        return;
    }
    engine::Frustum frustum;
    if (!rectangle->build_frustum(&frustum)) {
        return;
    }
    auto* const shader = selection_shader.get();
    if (shader == nullptr) {
        return;
    }
    auto flags = selection_vertex_flags;
    auto* const draw = engine::begin_dynamic_draw(context, shader, &flags);
    draw->begin_primitives(engine::DynamicPrimitiveType::quads);
    auto& buffer = *draw;
    buffer.packed_color = std::uint32_t{0x50ffffff};
    buffer.current_color_type = engine::VertexColorFormat::packed;
    draw->vertex_at(&frustum.corners[2].x);
    draw->vertex_at(&frustum.corners[0].x);
    draw->vertex_at(&frustum.corners[1].x);
    draw->vertex_at(&frustum.corners[3].x);
    draw->end_primitives();
    engine::end_dynamic_draw(draw);
}

void Editor::render_view_grid(engine::RendererContext* context, EditView* edit_view, engine::ViewState const* view_state,
                                engine::gui::Rect const* visible_rectangle) {
    if (edit_view->view_mode.grid == 0) {
        return;
    }
    auto const multisampling = context->get_boolean(engine::RendererContextBoolean::multisampling);
    if (multisampling) {
        context->set_boolean(engine::RendererContextBoolean::multisampling, false);
    }
    if (grid_renderer == nullptr) {
        grid_renderer = std::make_unique<EditorGridRenderer>();
    }
    edit_view->active_view->draw_grid(context, grid_renderer.get(), view_state, visible_rectangle->width, visible_rectangle->height, settings()->grid_size);
    if (multisampling) {
        context->set_boolean(engine::RendererContextBoolean::multisampling, true);
    }
}

namespace {
constexpr auto editor_views_window_style = engine::gui::WindowStyle::without_alpha_channel | engine::gui::WindowStyle::without_shadow | engine::gui::WindowStyle::without_fading |
                                          engine::gui::WindowStyle::always_active | engine::gui::WindowStyle::skinless | engine::gui::WindowStyle::base_window;

constexpr std::uint32_t text_field_flags = static_cast<std::uint32_t>(engine::gui::TextFieldFlag::right_aligned);

using engine::IntrusivePointer;

using engine::gui::Attachment;

using engine::gui::View;
}

void Editor::attach(View& view, bool left, bool right, bool top, bool bottom, std::int32_t left_margin, std::int32_t right_margin, std::int32_t top_margin,
            std::int32_t bottom_margin) {
    Attachment attachment{.left = left,
                          .right = right,
                          .top = top,
                          .bottom = bottom,
                          .left_margin = left_margin,
                          .right_margin = right_margin,
                          .top_margin = top_margin,
                          .bottom_margin = bottom_margin};
    view.set_attachment(attachment);
}

namespace {
template <typename Slot, typename Object>
void install(IntrusivePointer<Slot>& slot, IntrusivePointer<Object>&& created) {
    slot.reset(static_cast<Slot*>(created.release_ownership()));
}

void build_check_box(EditView* edit_view, IntrusivePointer<engine::gui::CheckBoxView>& slot, char const* text, bool checked, char const* tooltip,
                     IntrusivePointer<engine::RefObject> const& callback) {
    install(slot, engine::gui::create_check_box_view());
    auto& view = (*slot);
    view.set_text(text);
    view.set_boolean_value(checked);
    view.set_event_callback(callback);
    view.set_tooltip(tooltip);
    edit_view->add_child(&view);
}

void build_text_field(EditView* edit_view, IntrusivePointer<engine::gui::TextFieldView>& slot, IntrusivePointer<engine::RefObject> const& callback,
                      char const* tooltip, double value, double maximum, bool convert_to_unit) {
    std::uint32_t const flags = text_field_flags;
    install(slot, engine::gui::create_text_field_view(flags, engine::gui::TextFieldValueType::number));
    auto& view = (*slot);
    view.set_event_callback(callback);
    view.set_tooltip(tooltip);
    view.set_numeric_value(convert_to_unit ? unit_system().get()->length_to_unit(value) : value);
    slot->set_number_range(0.0, maximum);
    edit_view->add_child(&view);
}
}

EditorViews* Editor::obtain_views() {
    if (views != nullptr) {
        return views.get();
    }
    auto* const callback = new engine::gui::ObjectEventCallbackMemberImpl<Editor>(this, &Editor::handle_view_event);
    IntrusivePointer<engine::RefObject> callback_reference(callback);
    auto const style = editor_views_window_style;
    auto* const created_views = new EditorViews(&style);
    views.reset(created_views);
    views->splitter = engine::gui::create_splitter_view();
    attach((*views->splitter), true, true, true, true, 0, 0, 0, 0);
    auto border = engine::gui::create_border_view();
    border->set_border_type(engine::gui::BorderType::small);
    attach(*border.get(), true, true, true, true, 0, 0, 0, 0);
    border->add_child(views->splitter.get());
    views->content_view_object()->add_child(border.get());
    for (std::int32_t index = 0; index != 4; ++index) {
        auto const control_width = engine::gui::scaled(100);
        auto const control_height = engine::gui::scaled(100);
        engine::IntrusivePointer<EditView> const created_view(new EditView(index));
        auto* const edit_view = created_view.get();
        auto& view = (*edit_view);
        engine::gui::set_rect(view, {.x = 0, .y = 0, .width = control_width, .height = control_height});
        views->views[static_cast<std::size_t>(index)] = created_view;
        install(edit_view->scroll_view, engine::gui::create_scroll_view());
        view.add_child(edit_view->scroll_view.get());
        auto* const content = new EditViewContent();
        edit_view->content_view.reset(content);
        engine::gui::set_rect(*edit_view->content_view, {.x = 0, .y = 0, .width = 1, .height = 1});
        static_cast<EditViewContent*>(edit_view->content_view.get())->owner = edit_view;
        edit_view->scroll_view->add_child(edit_view->content_view.get());
        build_check_box(edit_view, edit_view->local_check_box, "Local", edit_view->view_mode.local != 0, "Select between Local and Global translation/rotation",
                        callback_reference);
        MenuShortcut{.key = 'g', .modifier = engine::KeyCode::alt}.assign_with_hint(*edit_view->local_check_box);
        build_check_box(edit_view, edit_view->snap_check_box, "Snap:", edit_view->view_mode.snap != 0, "Snap to nearest snap position or angle", callback_reference);
        MenuShortcut{.key = 'v', .modifier = engine::KeyCode::alt}.assign_with_hint(*edit_view->snap_check_box);
        build_text_field(edit_view, edit_view->snap_distance_field, callback_reference, "The snap distance", static_cast<double>(settings()->snap_distance), 1000.0,
                         true);
        install(edit_view->snap_distance_unit_label, engine::gui::create_label_view_with_text(current_length_unit_name()));
        view.add_child(edit_view->snap_distance_unit_label.get());
        build_text_field(edit_view, edit_view->snap_angle_field, callback_reference, "The snap angle", static_cast<double>(settings()->snap_angle), 90.0, false);
        install(edit_view->snap_angle_unit_label, engine::gui::create_label_view_with_text("\xc2\xb0"));
        view.add_child(edit_view->snap_angle_unit_label.get());
        install(edit_view->display_button, engine::gui::create_button_view_with_text("Display"));
        edit_view->display_button->set_event_callback(callback_reference);
        edit_view->display_button->set_tooltip("Show or hide specific object types");
        view.add_child(edit_view->display_button.get());
        install(edit_view->spline_view_mode_combo_box, engine::gui::create_combo_box_view());
        auto& spline_combo = (*edit_view->spline_view_mode_combo_box);
        for (auto const* item : {"None", "Spline", "Blocks", "Radius Comb XY", "Radius Comb Single", "Speed Comb", "G-Force Comb", "Time Comb"}) {
            edit_view->spline_view_mode_combo_box->add_item(item, true);
        }
        spline_combo.set_tooltip("The spline display type");
        spline_combo.set_event_callback(callback_reference);
        view.add_child(&spline_combo);
        install(edit_view->reset_view_button, engine::gui::create_button_view_with_text("Reset View"));
        edit_view->reset_view_button->set_event_callback(callback_reference);
        edit_view->reset_view_button->set_tooltip("Reset zoom and position of the orthogonal view (Home)");
        view.add_child(edit_view->reset_view_button.get());
        install(edit_view->field_of_view_label, engine::gui::create_label_view_with_text("FOV:"));
        view.add_child(edit_view->field_of_view_label.get());
        install(edit_view->field_of_view_slider, engine::gui::create_slider_view());
        auto* const slider = static_cast<engine::gui::SliderView*>(edit_view->field_of_view_slider.get());
        slider->set_range(90.0, 30.0);
        edit_view->field_of_view_slider->set_numeric_value(60.0);
        slider->set_vertical(false);
        edit_view->field_of_view_slider->set_event_callback(callback_reference);
        edit_view->field_of_view_slider->set_tooltip("The field of view angle for perspective views");
        view.add_child(edit_view->field_of_view_slider.get());
        install(edit_view->view_mode_combo_box, engine::gui::create_combo_box_view());
        auto& mode_combo = (*edit_view->view_mode_combo_box);
        for (auto const* item : {"Top", "Front", "Back", "Left", "Right", "Perspective", "Track"}) {
            edit_view->view_mode_combo_box->add_item(item, true);
        }
        mode_combo.set_event_callback(callback_reference);
        mode_combo.set_tooltip("The view type (Top, Front, Back, Left, Right are orthogonal views, all others are perspective views)");
        view.add_child(&mode_combo);
        auto* const frame = new EditViewFrame(index);
        edit_view->frame_view.reset(frame);
        frame->first = index == 0;
        engine::gui::set_rect(*frame, {.x = 0, .y = 0, .width = control_width, .height = control_height});
        attach((*frame), true, true, true, true, 0, 0, 0, 0);
        edit_view->frame_view->owner = edit_view;
        view.add_child(edit_view->frame_view.get());
        edit_view->layout_controls();
        views->splitter->add_child(&view);
    }
    return views.get();
}

namespace {
constexpr std::int32_t PICK_COMMAND_SLOT_COUNT = 5;
}

void Editor::delete_selection() {
    auto* const park = this->park.get();
    if (park == nullptr || pending_commands[0] != nullptr) {
        return;
    }
    for (std::int32_t index = 1; index < PICK_COMMAND_SLOT_COUNT; ++index) {
        if (pending_commands[static_cast<std::size_t>(index)] != nullptr) {
            return;
        }
    }
    {
        auto const coaster_index = -1;
        engine::IntrusivePointer<NLCommand> command{new DeleteSelectedPickObjectsCommand(this->park.get(), &coaster_index)};
        commit_reference(command.get());
    }
    {
        auto kept_coaster = std::move(coaster);
        reset_state();
        if (park->coaster_index(kept_coaster.get()) != -1) {
            coaster = std::move(kept_coaster);
        }
    }
    refresh_view_pending = true;
    refresh_second_pending = true;
    refresh_first_pending = true;
    refresh_third_pending = true;
    obtain_views()->refresh_views();
    redraw_pending = 1;
    refresh_panels();
}

bool Editor::window_key_down(std::int32_t key, std::int32_t, std::int32_t action) {
    if (input_blocked()) {
        return false;
    }
    if (action >= 1 && tool_mode == EditorToolMode::select_modify && engine::System::delete_key() == key) {
        delete_selection();
        return true;
    }
    auto const dialog_open = engine::gui::GuiState::instance()->has_dialog_window();
    auto* const look_view = mouse_look_view.get();
    auto* edit_view = look_view;
    if (edit_view == nullptr) {
        edit_view = hover_view;
        if (edit_view == nullptr) {
            edit_view = obtain_views()->views[0].get();
        }
    }
    if (dialog_open) {
        return false;
    }
    auto* const focus = engine::gui::focus_view();
    if (edit_view == nullptr) {
        return false;
    }
    if (focus != nullptr) {
        auto const focused = focus == edit_view || edit_view->content_view.get() == focus;
        if (!focused) {
            return false;
        }
    }
    auto* const active_view = edit_view->active_view;
    if (active_view->move(0.0f, look_view != nullptr)) {
        edit_view->invalidate_content();
        redraw_pending = 1;
        refresh_panels();
    }
    return false;
}

namespace {
constexpr std::size_t LAST_TEXTURE_LAYER_INDEX = 7;

struct ProfileOptionNameLess {
    bool operator()(EditorProfileOption const& left, EditorProfileOption const& right) const {
        return left.name < right.name;
    }
};
}

void Editor::refresh_coaster_window() {
    auto* const window = coaster_window.get();
    if (window == nullptr) {
        return;
    }
    auto const combo_reference = window->find_combo_box_view("edit.coaster.currentcoaster.combobox");
    auto* const combo = combo_reference.get();
    if (combo == nullptr) {
        return;
    }
    combo->clear_items(false);
    auto& entries = profile_lists.coaster_entries;
    entries.clear();
    combo->add_item("<None>", false);
    std::int32_t selected_index = 0;
    auto* const park = this->park.get();
    if (park != nullptr) {
        auto const coaster_count = static_cast<std::int32_t>(park->coasters.size());
        for (std::int32_t index = 0; index < coaster_count; ++index) {
            auto const reference = park->retain_coaster(index);
            auto& entry = entries.emplace_back();
            entry.name = reference->name();
            engine::to_lower(entry.name);
            entry.type = index;
        }
        std::sort(entries.begin(), entries.end(), ProfileOptionNameLess{});
        for (auto entry = entries.begin(); entry != entries.end(); ++entry) {
            auto const reference = park->retain_coaster(entry->type);
            auto const item_count = static_cast<std::int32_t>(combo->list->items.size());
            combo->add_item(reference->name().c_str(), true);
            if (reference.get() == coaster.get()) {
                selected_index = item_count;
            }
        }
    }
    combo->select_item(selected_index, false);
    combo->refresh_items();
}

void Editor::refresh_terrain_tools() {
    auto* const window = terrain_window.get();
    if (window == nullptr) {
        return;
    }
    auto const combo_reference = window->find_combo_box_view("edit.terrain.currentlayer.combobox");
    auto* const combo = combo_reference.get();
    if (combo == nullptr) {
        return;
    }
    combo->clear_items(false);
    std::int32_t last_layer = -1;
    auto* const park = this->park.get();
    auto* const terrain = park != nullptr ? park->terrain.get() : nullptr;
    if (terrain != nullptr) {
        auto const layer_count = terrain->layer_count;
        ASSERT(layer_count > 0);
        last_layer = layer_count - 1;
        std::string label;
        if (layer_count == 1) {
            label.assign(terrain->texture_layers[0].name);
            label.append(" [Autopaint]");
            combo->add_item(label.c_str(), false);
        } else {
            for (std::size_t index = 0;; ++index) {
                auto const& layer = terrain->texture_layers[index];
                label.assign(layer.name);
                if (layer.autopaint_enabled != 0) {
                    label.append(" [Autopaint]");
                }
                combo->add_item(label.c_str(), false);
                if (index != 0 && layer_count == static_cast<std::int32_t>(index) + 1) {
                    break;
                }
                ASSERT(index != LAST_TEXTURE_LAYER_INDEX);
            }
        }
    }
    auto const current = terrain_layer_index;
    auto const clamped = current < last_layer ? current : last_layer;
    terrain_layer_index = current >= 0 ? clamped : -1;
    combo->select_item(terrain_layer_index, false);
    combo->refresh_items();
}

void Editor::show_material_window(engine::FilePath const* path) {
    if (material_editor_owner == nullptr) {
        material_editor_owner = std::make_unique<EditorWindowSlotOwner>();
    }
    auto const shown = material_editor_owner->material_editor_shown();
    if (path == nullptr) {
        if (!shown) {
            material_editor_owner->show_material_editor();
        }
        return;
    }
    if (shown) {
        return;
    }
    material_editor_owner->show_material_editor();
    material_editor_owner->load_material_editor(path);
}

void Editor::show_environment_editor() {
    auto centered = false;
    if (environment_editor_window == nullptr) {
        environment_editor_window = engine::IntrusivePointer<engine::gui::Window>{new EnvironmentEditorDialog()};
        centered = true;
    } else if (environment_editor_window->is_open()) {
        return;
    }
    environment_editor_window->set_centered(centered);
    environment_editor_window->show();
}

engine::IntrusivePointer<NLCommand> Editor::create_track_edit_command(TrackEditCommandType type, Park* park, std::int32_t coaster_index) {
    switch (type) {
    case TrackEditCommandType::clear_generated_supports:
        return engine::IntrusivePointer<NLCommand>{new ClearGeneratedSupportsCommand(park, coaster_index)};
    case TrackEditCommandType::segment_settings:
        return engine::IntrusivePointer<NLCommand>{new SegmentSettingsCommand(park, coaster_index)};
    case TrackEditCommandType::atomize_prefabs:
        return engine::IntrusivePointer<NLCommand>{new AtomizePrefabsCommand(park, coaster_index)};
    case TrackEditCommandType::support_beam_nodes_to_free_nodes:
        return engine::IntrusivePointer<NLCommand>{new SupportBeamNodesToFreeNodesCommand(park, coaster_index)};
    default:
        return {};
    }
}

void Editor::segment_settings() {
    auto* const park = this->park.get();
    if (park == nullptr) {
        return;
    }
    auto* const coaster = this->coaster.get();
    if (coaster == nullptr) {
        return;
    }
    auto const coaster_index = park->coaster_index(coaster);
    auto command = create_track_edit_command(TrackEditCommandType::segment_settings, park, coaster_index);
    commit_reference(command.get());
}

void Editor::special_track_properties() {
    auto* const park = this->park.get();
    if (park == nullptr) {
        return;
    }
    auto* const coaster = this->coaster.get();
    if (coaster == nullptr) {
        return;
    }
    auto* const special_track = coaster->selected_special_track(nullptr);
    if (special_track == nullptr) {
        return;
    }
    auto const coaster_index = park->coaster_index(coaster);
    auto const special_track_index = coaster->special_track_index(special_track);
    engine::IntrusivePointer<NLCommand> const command{new SpecialTrackPropertiesCommand(park, coaster_index, special_track_index)};
    commit_reference(command.get());
}

void Editor::clear_commands() {
    auto* const current_park = park.get();
    if (current_park == nullptr) {
        return;
    }
    current_park->clear();
}
}
