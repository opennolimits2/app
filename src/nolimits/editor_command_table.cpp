#include "nolimits/editor_commands.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui_message_dialog.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/nlvm/api_documentation_generator.hpp"
#include "engine/nlvm/class_source_path.hpp"
#include "nolimits/alphanizer_dialog.hpp"
#include "nolimits/altpac_dialog.hpp"
#include "nolimits/commands/park_environment_command.hpp"
#include "nolimits/editor_import_export_commands.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_loading.hpp"
#include "nolimits/park_package.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/script_editor_dialog.hpp"
#include "nolimits/script_runner.hpp"
#include "nolimits/setup_dialog.hpp"
#include "nolimits/sound_looper_dialog.hpp"
#include "nolimits/spline_export_dialog.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/tree_tool_window.hpp"
#include "nolimits/video_colors_decode.hpp"

#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace nolimits {

namespace {

constexpr std::uint8_t instantiable_load_flag = 0x8;
constexpr std::int32_t job_message_level = 10;

}

void invoke_editor_command(EditorCommand command, EditorCommandClosure* closure) {
    switch (command) {
    case EditorCommand::file_new:
        return closure->editor->file_new();
    case EditorCommand::file_open:
        return closure->editor->file_open();
    case EditorCommand::file_save:
        return closure->editor->file_save();
    case EditorCommand::file_close:
        return closure->editor->file_close();
    case EditorCommand::file_savepackage:
        return closure->editor->file_save_package();
    case EditorCommand::file_extractpackage:
        return closure->editor->file_extract_package();
    case EditorCommand::file_end:
        return closure->editor->file_end();
    case EditorCommand::file_preferences:
        return closure->editor->file_preferences();
    case EditorCommand::file_setup:
        return Main::instance()->show_setup();
    case EditorCommand::file_clearrecent:
        return editor_command_file_clearrecent(closure);
    case EditorCommand::help_help:
        return HelpBrowser::open_page("index.html");
    case EditorCommand::gui_undo:
        return closure->editor->gui_undo();
    case EditorCommand::gui_redo:
        return closure->editor->gui_redo();
    case EditorCommand::gui_copy:
        return closure->editor->prepare_path_list();
    case EditorCommand::gui_paste:
        return closure->editor->paste();
    case EditorCommand::gui_delete:
        return closure->editor->delete_selection();
    case EditorCommand::park_settings:
        return closure->editor->park_settings();
    case EditorCommand::park_overlays:
        return closure->editor->show_overlay_panel();
    case EditorCommand::park_environment: {
        auto* const editor = closure->editor;
        if (editor->park == nullptr) {
            return;
        }
        engine::IntrusivePointer<NLCommand> const environment_command{new ParkEnvironmentCommand(editor->park.get())};
        editor->commit_reference(environment_command.get());
        return;
    }
    case EditorCommand::park_setinitialpos:
        return closure->editor->set_initial_position();
    case EditorCommand::park_resetinitialpos:
        return closure->editor->reset_initial_position();
    case EditorCommand::park_movetoinitialpos: {
        if (auto* const park = closure->editor->park.get(); park != nullptr) {
            update_park_start_view(park);
        }
        return;
    }
    case EditorCommand::coaster_new:
        return closure->editor->coaster_new();
    case EditorCommand::coaster_importcoaster:
        return closure->editor->import_coaster();
    case EditorCommand::coaster_delete:
        return closure->editor->delete_coaster();
    case EditorCommand::coaster_move:
        return editor_command_coaster_move(closure);
    case EditorCommand::coaster_mirror:
        return editor_command_coaster_mirror(closure);
    case EditorCommand::coaster_rotate:
        return editor_command_coaster_rotate(closure);
    case EditorCommand::coaster_properties:
        return closure->editor->coaster_properties();
    case EditorCommand::coaster_togglefreeze:
        return closure->editor->toggle_coaster_frozen();
    case EditorCommand::track_segmentsettings:
        return closure->editor->segment_settings();
    case EditorCommand::track_sectiontype:
        return closure->editor->on_section_type();
    case EditorCommand::track_sectionsettings:
        return closure->editor->section_settings();
    case EditorCommand::track_connect:
        return closure->editor->on_connect();
    case EditorCommand::track_splitup:
        return closure->editor->on_split_up();
    case EditorCommand::track_makestraight:
        return closure->editor->on_make_straight(false);
    case EditorCommand::track_makestraight2d:
        return closure->editor->on_make_straight(true);
    case EditorCommand::choosespecialtrack:
        return closure->editor->on_choose_special_track();
    case EditorCommand::specialtrackproperties:
        return closure->editor->special_track_properties();
    case EditorCommand::element_addelement:
        return closure->editor->add_element();
    case EditorCommand::element_newformulaelement: {
        auto* const window = closure->editor->obtain_formula_element_dialog();
        if (window->shown) {
            return;
        }
        window->show();
        return;
    }
    case EditorCommand::element_forcevectordesigner: {
        auto* const window = closure->editor->obtain_force_vector_designer_dialog();
        if (window->shown) {
            return;
        }
        window->show();
        return;
    }
    case EditorCommand::element_savetrack:
        return closure->editor->save_track_element();
    case EditorCommand::element_depump:
        return closure->editor->depump();
    case EditorCommand::view_vertexpanel:
        return closure->editor->show_vertex_panel(true);
    case EditorCommand::view_rollpointpanel:
        return closure->editor->show_rollpoint_panel(true);
    case EditorCommand::view_4dparameterpanel:
        return closure->editor->show_parameter_panel(true);
    case EditorCommand::view_tracktriggerpanel:
        return closure->editor->show_trigger_panel(true);
    case EditorCommand::view_consolewindow: {
        if (status_window_visible()) {
            hide_status_window();
            return;
        }
        show_status_window();
        return;
    }
    case EditorCommand::supports_cleargenerated:
        return closure->editor->clear_generated_supports();
    case EditorCommand::supports_atomizeprefab:
        return closure->editor->atomize_prefabs();
    case EditorCommand::supports_define: {
        auto* const editor = closure->editor;
        if (editor->park == nullptr || editor->coaster == nullptr) {
            return;
        }
        editor->prepare_path_list();
        return;
    }
    case EditorCommand::supports_beamnodetofreenode:
        return closure->editor->beam_nodes_to_free_nodes();
    case EditorCommand::supports_chooseprefab:
        return closure->editor->choose_prefab(false);
    case EditorCommand::supports_supportspanel:
        return closure->editor->show_support_settings_panel(true);
    case EditorCommand::supports_freenodepanel:
        return closure->editor->show_free_node_panel(true);
    case EditorCommand::supports_prefabpanel:
        return closure->editor->show_prefab_panel(true);
    case EditorCommand::supports_woodengenerator:
        return closure->editor->generate_wooden_supports();
    case EditorCommand::terrain_clearmarkers: {
        auto* const editor = closure->editor;
        if (editor->park == nullptr || editor->park->terrain == nullptr) {
            return;
        }
        editor->park->terrain->update_edit_state();
        editor->obtain_views()->refresh_views();
        editor->refresh_menu_pending = true;
        editor->redraw_pending = 1;
        editor->refresh_panels();
        return;
    }
    case EditorCommand::terrain_selectrectmarkers: {
        auto* const editor = closure->editor;
        if (editor->park == nullptr || editor->park->terrain == nullptr) {
            return;
        }
        if (!editor->park->terrain->select_marker_rectangle()) {
            return;
        }
        editor->obtain_views()->refresh_views();
        editor->redraw_pending = 1;
        editor->refresh_panels();
        return;
    }
    case EditorCommand::terrain_settings:
        return closure->editor->terrain_settings();
    case EditorCommand::terrain_smooth:
        return closure->editor->terrain_smooth();
    case EditorCommand::terrain_setheight:
        return closure->editor->terrain_set_height();
    case EditorCommand::terrain_flatten:
        return closure->editor->terrain_flatten();
    case EditorCommand::terrain_generate:
        return closure->editor->terrain_generate();
    case EditorCommand::terrain_recomputebackground:
        return closure->editor->recompute_background();
    case EditorCommand::terrain_autopaint:
        return closure->editor->terrain_autopaint();
    case EditorCommand::scenery_choose:
        return closure->editor->scenery_choose();
    case EditorCommand::scenery_choosefromselected: {
        auto* const editor = closure->editor;
        if (editor->park == nullptr) {
            return;
        }
        auto* const instance = editor->park->single_selected_scene_object_instance(nullptr);
        if (instance == nullptr) {
            return;
        }
        auto* const scene_object = instance->scene_object.get();
        if ((scene_object->load_flags & instantiable_load_flag) == 0) {
            return;
        }
        editor->open_scenery_object(&scene_object->path);
        return;
    }
    case EditorCommand::scenery_properties:
        return closure->editor->show_instance_panel();
    case EditorCommand::scenery_nl2scoeditor:
        return closure->editor->open_scene_object_editor(nullptr);
    case EditorCommand::scenery_nl2mateditor:
        return closure->editor->show_material_window(nullptr);
    case EditorCommand::showoverview: {
        auto* const editor = closure->editor;
        editor->obtain_overview_panel()->show();
        editor->refresh_menu_pending = true;
        editor->refresh_panels();
        return;
    }
    case EditorCommand::scenery_reload:
        return closure->editor->scenery_reload();
    case EditorCommand::park_environmenteditor:
        return closure->editor->show_environment_editor();
    case EditorCommand::scenery_lightpatterncreator: {
        auto* const editor = closure->editor;
        if (editor->alt_pac_tool == nullptr) {
            editor->alt_pac_tool = std::make_unique<AltpacDialog>();
        }
        editor->alt_pac_tool->show();
        return;
    }
    case EditorCommand::scripting_nl2scripteditor: {
        engine::FilePath const base;
        engine::IntrusivePointer<NL2ScriptEditorDialog> const editor{new NL2ScriptEditorDialog(false, nullptr, &base)};
        editor->run_modal();
        return;
    }
    case EditorCommand::scripting_executeplugin:
        return closure->editor->execute_plugin();
    case EditorCommand::importexport_importtrack: {
        auto* const editor = closure->editor;
        if (editor->park == nullptr || editor->coaster == nullptr) {
            return;
        }
        import_track_spline(editor->park.get(), editor->coaster.get());
        return;
    }
    case EditorCommand::importexport_exporttrack: {
        auto* const editor = closure->editor;
        if (editor->park == nullptr || editor->coaster == nullptr) {
            return;
        }
        export_track_data(editor->park.get(), editor->coaster.get(), TrackExportTable::spline);
        return;
    }
    case EditorCommand::importexport_importscenery: {
        auto* const editor = closure->editor;
        if (editor->park == nullptr) {
            return;
        }
        editor->import_scenery();
        return;
    }
    case EditorCommand::importexport_exportscenery: {
        auto* const park = closure->editor->park.get();
        if (park == nullptr) {
            return;
        }
        export_scenery(park);
        return;
    }
    case EditorCommand::importexport_importsupports: {
        auto* const editor = closure->editor;
        if (editor->park == nullptr || editor->coaster == nullptr) {
            return;
        }
        editor->import_supports();
        return;
    }
    case EditorCommand::importexport_exportsupports: {
        auto* const editor = closure->editor;
        if (editor->park == nullptr || editor->coaster == nullptr) {
            return;
        }
        export_supports(editor->park.get(), editor->coaster.get());
        return;
    }
    case EditorCommand::importexport_importterrain: {
        auto* const editor = closure->editor;
        import_terrain(editor->park.get(), editor);
        return;
    }
    case EditorCommand::importexport_exportterrain:
        return export_terrain(closure->editor->park.get());
    case EditorCommand::importexport_terrainfromscenery:
        return closure->editor->terrain_from_scenery();
    case EditorCommand::importexport_exportterrainlayer: {
        auto* const editor = closure->editor;
        if (editor->park == nullptr) {
            return;
        }
        editor->park->export_terrain_layer_material(editor->terrain_layer_index);
        return;
    }
    case EditorCommand::scripting_videocolorsdecode:
        return on_video_colors_decode();
    case EditorCommand::scripting_generateapistubs: {
        auto const confirm_buttons = engine::gui::MessageDialogFlag::ok_cancel | engine::gui::MessageDialogFlag::info_icon;
        if (engine::gui::MessageDialog::show_modal("Generate API Stubs", "This is a simple tool that generates the scripting API as empty stub files.\nThese may be usefull for developing with Java(tm) IDEs.", &confirm_buttons) != engine::gui::DialogResult::accepted) {
            return;
        }
        engine::FilePath chosen;
        auto accepted = false;
        {
            engine::FilePath const initial;
            accepted = choose_folder_dialog("Select Output Folder", "f0124f19-c9e8-4769-8f92-477a03c7b6e6", &initial, &chosen);
        }
        if (!accepted) {
            return;
        }
        engine::nlvm::ApiDocumentationGenerator generator;
        generator.directory.assign(chosen);
        generator.output_directory.assign(generator.directory);
        generator.output_directory.append_component("nolimits2_api_stubs");
        generator.stub_mode = true;
        std::vector<engine::nlvm::ClassSourcePath> roots;
        roots.push_back({.path = virtual_machine_class_root(), .is_class_root = 1});
        generator.generate(roots);
        return;
    }
    case EditorCommand::importexport_exporttrackspeeds: {
        auto* const editor = closure->editor;
        if (editor->park == nullptr || editor->coaster == nullptr) {
            return;
        }
        export_track_data(editor->park.get(), editor->coaster.get(), TrackExportTable::speed);
        return;
    }
    case EditorCommand::importexport_exporttracksections: {
        auto* const editor = closure->editor;
        if (editor->park == nullptr || editor->coaster == nullptr) {
            return;
        }
        export_track_data(editor->park.get(), editor->coaster.get(), TrackExportTable::section);
        return;
    }
    case EditorCommand::experimental_soundlooper: {
        engine::IntrusivePointer<SoundLooperDialog> const looper{new SoundLooperDialog()};
        looper->run_modal();
        return;
    }
    case EditorCommand::develop_treeittool: {
        auto* const editor = closure->editor;
        if (editor->tree_tool == nullptr) {
            editor->tree_tool = std::make_unique<TreeToolWindow>();
        }
        if (editor->tree_tool->is_open()) {
            return;
        }
        editor->tree_tool->show();
        return;
    }
    case EditorCommand::file_reloadpark: {
        auto* const editor = closure->editor;
        if (editor->park == nullptr) {
            return;
        }
        engine::FilePath path;
        auto* const package = park_package.get();
        path.assign(package != nullptr ? package->package_path : editor->park->park_file());
        if (path.text.empty()) {
            return;
        }
        engine::JobState job;
        if (editor->confirm_close(&job)) {
            open_park_in_editor(nullptr, &job, &path);
        }
        engine::show_job_messages(&job, job_message_level);
        return;
    }
    case EditorCommand::develop_unfreezeall:
        return closure->editor->set_all_coasters_frozen(false);
    case EditorCommand::develop_freezeall:
        return closure->editor->set_all_coasters_frozen(true);
    case EditorCommand::experimental_alphanizer: {
        engine::IntrusivePointer<AlphanizerDialog> const alphanizer{new AlphanizerDialog()};
        alphanizer->run_modal();
        return;
    }
    }
}

}
