#include "nolimits/nl2sco_editor_window.hpp"

#include "engine/allege.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_message_dialog.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/list_item.hpp"
#include "engine/gui/list_view.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "engine/material.hpp"
#include "engine/model.hpp"
#include "engine/scene_model.hpp"
#include "engine/shader_program.hpp"
#include "engine/string_tools.hpp"
#include "engine/text_format.hpp"
#include "engine/gui/bitmap_preview_loader.hpp"
#include "nolimits/chosen_files.hpp"
#include "nolimits/coaster_properties_dialog.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/editor_import_coaster.hpp"
#include "nolimits/editor_scenery_commands.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/material_browser.hpp"
#include "nolimits/menu_shortcuts.hpp"
#include "nolimits/model_material.hpp"
#include "nolimits/model_object_names.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/nl2sco_user_color_dialog.hpp"
#include "nolimits/nl2sco_user_texture_dialog.hpp"
#include "nolimits/nl2mat_material_program.hpp"
#include "nolimits/nl2sco_clip_dialog.hpp"
#include "nolimits/nl2sco_light_dialog.hpp"
#include "nolimits/nl2sco_lod_dialog.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/setup_dialog.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace nolimits {
namespace {
using ButtonHandler = void (NL2SCOEditorWindow::*)();

struct ButtonBinding {
    char const* identifier;
    ButtonHandler handler;
};

struct IgnoredModificationsScope {
    bool& ignore_modifications;
    bool const previous;

    explicit IgnoredModificationsScope(bool& flag) : ignore_modifications(flag), previous(flag) {
        ignore_modifications = true;
    }

    ~IgnoredModificationsScope() {
        ignore_modifications = previous;
    }

    IgnoredModificationsScope(IgnoredModificationsScope const&) = delete;
    IgnoredModificationsScope& operator=(IgnoredModificationsScope const&) = delete;
};

constexpr std::array BUTTON_BINDINGS = {
    ButtonBinding{"open.button", &NL2SCOEditorWindow::open_file},
    ButtonBinding{"close.button", &NL2SCOEditorWindow::close_file},
    ButtonBinding{"save.button", &NL2SCOEditorWindow::save},
    ButtonBinding{"saveas.button", &NL2SCOEditorWindow::save_as},
    ButtonBinding{"new.button", &NL2SCOEditorWindow::create_new},
    ButtonBinding{"browsemodelpath.button", &NL2SCOEditorWindow::browse_model_path},
    ButtonBinding{"browsepreview.button", &NL2SCOEditorWindow::browse_preview},
    ButtonBinding{"browsecontentpath.button", &NL2SCOEditorWindow::browse_content_path},
    ButtonBinding{"addlod.button", &NL2SCOEditorWindow::add_lod},
    ButtonBinding{"removelod.button", &NL2SCOEditorWindow::remove_lod},
    ButtonBinding{"lodsetting.button", &NL2SCOEditorWindow::lod_settings},
    ButtonBinding{"addclip.button", &NL2SCOEditorWindow::add_clip},
    ButtonBinding{"removeclip.button", &NL2SCOEditorWindow::remove_clip},
    ButtonBinding{"clipsetting.button", &NL2SCOEditorWindow::clip_settings},
    ButtonBinding{"addlight.button", &NL2SCOEditorWindow::add_light},
    ButtonBinding{"removelight.button", &NL2SCOEditorWindow::remove_light},
    ButtonBinding{"lightsettings.button", &NL2SCOEditorWindow::light_settings},
    ButtonBinding{"duplicatelight.button", &NL2SCOEditorWindow::duplicate_light},
    ButtonBinding{"removematerial.button", &NL2SCOEditorWindow::remove_material},
    ButtonBinding{"selectmaterial.button", &NL2SCOEditorWindow::select_material},
    ButtonBinding{"editmaterial.button", &NL2SCOEditorWindow::edit_material},
    ButtonBinding{"addusertexture.button", &NL2SCOEditorWindow::add_user_texture},
    ButtonBinding{"removeusertexture.button", &NL2SCOEditorWindow::remove_user_texture},
    ButtonBinding{"usertexturesettings.button", &NL2SCOEditorWindow::user_texture_settings},
    ButtonBinding{"addusercolor.button", &NL2SCOEditorWindow::add_user_color},
    ButtonBinding{"removeusercolor.button", &NL2SCOEditorWindow::remove_user_color},
    ButtonBinding{"usercolorsettings.button", &NL2SCOEditorWindow::user_color_settings},
    ButtonBinding{"generatenewuniqueidentifier.button", &NL2SCOEditorWindow::generate_new_unique_identifier},
    ButtonBinding{"scriptsettings.button", &NL2SCOEditorWindow::edit_script_settings},
    ButtonBinding{"scriptparametersettings.button", &NL2SCOEditorWindow::edit_script_parameter},
};
}

bool NL2SCOEditorWindow::mark_modified() {
    if (!ignore_modifications && file_open) {
        modified = true;
        update_title();
    }
    return true;
}

bool NL2SCOEditorWindow::handle_pressed(engine::gui::GUIObject* source) {
    for (auto const& binding : BUTTON_BINDINGS) {
        if (source->has_identifier(binding.identifier)) {
            (this->*binding.handler)();
            return true;
        }
    }
    auto* const window = this;
    if (source->has_identifier("addscriptdesc.button")) {
        if (!scene_object.scripts.add_description(window, "Scene Object Base", base_path)) {
            return true;
        }
        return mark_modified();
    }
    if (source->has_identifier("addscriptdescfile.button")) {
        if (!scene_object.scripts.add_description_file(window, "Scene Object Base", base_path)) {
            return true;
        }
        return mark_modified();
    }
    if (source->has_identifier("removescript.button")) {
        scene_object.scripts.remove_selected_script(window, base_path);
        return mark_modified();
    }
    if (source->has_identifier("addscriptparameter.button")) {
        if (!scene_object.scripts.add_parameter(window, "Scene Object Base", base_path)) {
            return true;
        }
        return mark_modified();
    }
    if (source->has_identifier("removescriptparameter.button")) {
        scene_object.scripts.remove_selected_parameter(window, base_path);
        return mark_modified();
    }
    if (source->has_identifier("scriptparameterup.button")) {
        move_script_parameter(-1);
        return true;
    }
    if (source->has_identifier("scriptparameterdown.button")) {
        move_script_parameter(1);
        return true;
    }
    if (source->has_identifier("rescanmaterials.button")) {
        rescan_materials = true;
        rebuild_controls();
        return true;
    }
    return false;
}

void NL2SCOEditorWindow::edit_script_settings() {
    if (scene_object.scripts.edit_selected_script(this, "Scene Object Base", base_path)) {
        mark_modified();
    }
}

void NL2SCOEditorWindow::edit_script_parameter() {
    if (scene_object.scripts.edit_selected_parameter(this, "Scene Object Base", base_path)) {
        mark_modified();
    }
}

void NL2SCOEditorWindow::move_script_parameter(std::int32_t offset) {
    if (scene_object.scripts.move_selected_parameter(this, base_path, offset)) {
        mark_modified();
    }
}

namespace {
constexpr std::int32_t APPENDED_CLIP = -1;
}

NL2SCOClipDialog* NL2SCOEditorWindow::create_clip_dialog() {
    return new NL2SCOClipDialog(&base_path, &scene_object.model_path);
}

void NL2SCOEditorWindow::add_clip() {
    if (!transfer_data(true, "modelpath.textfield")) {
        return;
    }
    if (!transfer_data(true, "contentpath.textfield")) {
        return;
    }
    engine::IntrusivePointer<NL2SCOClipDialog> const sub_dialog{create_clip_dialog()};
    if (sub_dialog->run_modal() == engine::gui::DialogResult::accepted) {
        apply_clip(sub_dialog->clip, APPENDED_CLIP);
        mark_modified_if_open();
    }
    rebuild_controls();
}

void NL2SCOEditorWindow::clip_settings() {
    auto const list = find_list_view("clip.list");
    if (list.get() != nullptr) {
        auto const selected = list->selected_index();
        auto& clips = scene_object.clips;
        if (selected >= 0 && clips.size() > static_cast<std::uint32_t>(selected)) {
            engine::IntrusivePointer<NL2SCOClipDialog> const sub_dialog{create_clip_dialog()};
            sub_dialog->clip.assign(clips[static_cast<std::uint32_t>(selected)]);
            if (sub_dialog->run_modal() == engine::gui::DialogResult::accepted) {
                apply_clip(sub_dialog->clip, selected);
                mark_modified_if_open();
            }
        }
    }
    rebuild_controls();
}

void NL2SCOEditorWindow::apply_clip(SceneObjectClip const& clip, std::int32_t index) {
    auto append = index == APPENDED_CLIP;
    auto replaced = APPENDED_CLIP;
    auto& clips = scene_object.clips;
    auto const count = static_cast<std::int32_t>(clips.size());
    if (count >= 1) {
        std::int32_t found = APPENDED_CLIP;
        for (std::int32_t position = 0; position != count; ++position) {
            auto const& entry = clips[static_cast<std::uint32_t>(position)];
            if (clip.whole_model != 0 ? entry.whole_model != 0 : entry.mesh == clip.mesh) {
                found = position;
                break;
            }
        }
        if (found != APPENDED_CLIP) {
            clips[static_cast<std::uint32_t>(found)].assign(clip);
            append = false;
            replaced = found == index || index == APPENDED_CLIP ? APPENDED_CLIP : index;
        }
    }
    if (replaced == APPENDED_CLIP) {
        if (index != APPENDED_CLIP && !append) {
            clips[static_cast<std::uint32_t>(index)].assign(clip);
            mark_modified_if_open();
        }
    } else {
        clips.erase(clips.begin() + replaced);
        mark_modified_if_open();
    }
    if (append) {
        clips.push_back(clip);
        mark_modified_if_open();
    }
}

namespace {
constexpr std::uint32_t AUTOPLANT_FLAG = scene_object_flags::AUTOPLANT;

constexpr std::uint32_t WORLD_ENTITY_FLAG = scene_object_flags::world_entity;

constexpr std::uint32_t UNIFORM_RANDOM_SCALE_FLAG = scene_object_flags::UNIFORM_RANDOM_SCALE;

constexpr std::uint32_t ADJUST_TERRAIN_SLOPE_FLAG = scene_object_flags::ADJUST_TERRAIN_SLOPE;

constexpr std::uint32_t PLAY_KEYFRAME_LOOP_FLAG = scene_object_flags::PLAY_KEYFRAME_LOOP;
}

bool NL2SCOEditorWindow::selection_made(engine::IntrusivePointer<engine::gui::ListView> const& list) {
    return list.get() != nullptr && list->selected_index() != -1;
}

void NL2SCOEditorWindow::rebuild_controls() {
    if (updating_controls) {
        return;
    }
    IgnoredModificationsScope const ignored_modifications(ignore_modifications);
    updating_controls = true;
    auto const open = file_open;
    auto const base_size = base_path.text.size();
    auto const base_present = base_size != 0;
    if (rescan_materials) {
        if (transfer_data(true, "modelpath.textfield") && transfer_data(true, "contentpath.textfield")) {
            scan_model_materials();
        } else {
            model_material_names.clear();
        }
        rescan_materials = false;
    }
    fill_lod_list();
    fill_clip_list();
    fill_light_list();
    fill_material_list();
    auto* const window = this;
    scene_object.scripts.fill_script_list(window, base_path, -1, (scene_object.flags & WORLD_ENTITY_FLAG) == 0);
    scene_object.scripts.fill_parameter_list(window, base_path, -1, (scene_object.flags & WORLD_ENTITY_FLAG) == 0);
    fill_user_texture_list();
    fill_user_color_list();
    window->set_view_enabled("new.button", true);
    window->set_view_enabled("save.button", open && !loaded_path.text.empty() && loaded_path.is_file_system_path());
    window->set_view_enabled("saveas.button", open);
    window->set_view_enabled("path.textfield", open);
    window->set_view_enabled("description.textfield", open);
    window->set_view_enabled("defaultinstancename.textfield", open);
    auto const paths_editable = open && base_present;
    window->set_view_enabled("modelpath.textfield", paths_editable);
    window->set_view_enabled("previewpath.textfield", paths_editable);
    window->set_view_enabled("contentpath.textfield", paths_editable);
    window->set_view_enabled("worldentity.checkbox", open);
    window->set_view_enabled("playkeyframes.checkbox", open && (scene_object.flags & WORLD_ENTITY_FLAG) == 0);
    window->set_view_enabled("randomkeyframeoffset.checkbox",
                             open && (scene_object.flags & WORLD_ENTITY_FLAG) == 0 && (scene_object.flags & PLAY_KEYFRAME_LOOP_FLAG) != 0);
    window->set_view_enabled("generatenewuniqueidentifier.button", open);
    if (!open) {
        window->set_view_string("uniqueidentifier.textfield", "");
    }
    if ((scene_object.flags & WORLD_ENTITY_FLAG) != 0) {
        window->set_view_boolean("playkeyframes.checkbox", false);
        scene_object.flags &= ~PLAY_KEYFRAME_LOOP_FLAG;
        if (developer_mode()) {
            window->set_view_boolean("skinning.checkbox", false);
        }
        scene_object.flags &= ~scene_object_flags::skinning;
    }
    window->set_view_visible("privateprototype.checkbox", false);
    if (developer_mode()) {
        window->set_view_visible("skinning.checkbox", true);
        window->set_view_enabled("skinning.checkbox", open && (scene_object.flags & WORLD_ENTITY_FLAG) == 0);
    } else {
        window->set_view_visible("skinning.checkbox", false);
    }
    window->set_view_enabled("force3dssmoothing.checkbox", open);
    window->set_view_enabled("browsemodelpath.button", paths_editable);
    window->set_view_enabled("browsepreview.button", paths_editable);
    window->set_view_enabled("browsecontentpath.button", paths_editable);
    window->set_view_enabled("close.button", open);
    window->set_view_enabled("baseoffsetx.textfield", open);
    window->set_view_enabled("baseoffsety.textfield", open);
    window->set_view_enabled("baseoffsetz.textfield", open);
    window->set_view_enabled("lockonterrain.checkbox", open);
    window->set_view_enabled("baserotx.textfield", open);
    window->set_view_enabled("baseroty.textfield", open);
    window->set_view_enabled("baserotz.textfield", open);
    window->set_view_enabled("hiderot.checkbox", open);
    window->set_view_enabled("allowrotation.checkbox", open);
    window->set_view_enabled("modelfileoriginpivot.checkbox", open);
    window->set_view_enabled("adjustterrainslope.checkbox", open);
    window->set_view_enabled("randomrotx.checkbox", (scene_object.flags & ADJUST_TERRAIN_SLOPE_FLAG) == 0 && open);
    window->set_view_enabled("randomroty.checkbox", open);
    window->set_view_enabled("randomrotz.checkbox", (scene_object.flags & ADJUST_TERRAIN_SLOPE_FLAG) == 0 && open);
    window->set_view_enabled("randomrotx.textfield",
                             (scene_object.flags & scene_object_flags::RANDOM_ROTATION_X) != 0 && (scene_object.flags & ADJUST_TERRAIN_SLOPE_FLAG) == 0 && open);
    window->set_view_enabled("randomroty.textfield", open && (scene_object.flags & scene_object_flags::RANDOM_ROTATION_Y) != 0);
    window->set_view_enabled("randomrotz.textfield",
                             (scene_object.flags & scene_object_flags::RANDOM_ROTATION_Z) != 0 && (scene_object.flags & ADJUST_TERRAIN_SLOPE_FLAG) == 0 && open);
    window->set_view_enabled("autoplant.checkbox", open);
    window->set_view_enabled("autoplantspacingjitter.textfield", open && (scene_object.flags & AUTOPLANT_FLAG) != 0);
    window->set_view_enabled("autoplantmaxdistvariation.textfield", open && (scene_object.flags & AUTOPLANT_FLAG) != 0);
    window->set_view_enabled("autoplantspacing.textfield", open && (scene_object.flags & AUTOPLANT_FLAG) != 0);
    if (!open || (scene_object.flags & AUTOPLANT_FLAG) == 0) {
        window->set_view_numeric("autoplantspacing.textfield", unit_system().get()->length_to_unit(1.0));
    }
    window->set_view_enabled("basescalex.textfield", open);
    window->set_view_enabled("basescaley.textfield", open);
    window->set_view_enabled("basescalez.textfield", open);
    window->set_view_enabled("randomscalex.checkbox", open);
    window->set_view_enabled("randomscaley.checkbox", open && (scene_object.flags & UNIFORM_RANDOM_SCALE_FLAG) == 0);
    window->set_view_enabled("randomscalez.checkbox", open && (scene_object.flags & UNIFORM_RANDOM_SCALE_FLAG) == 0);
    window->set_view_enabled("uniformrandomscale.checkbox", open);
    window->set_view_enabled("randomscalex.textfield", open && (scene_object.flags & scene_object_flags::RANDOM_SCALE_X) != 0);
    window->set_view_enabled("randomscaley.textfield",
                             open && (scene_object.flags & scene_object_flags::RANDOM_SCALE_Y) != 0 && (scene_object.flags & UNIFORM_RANDOM_SCALE_FLAG) == 0);
    window->set_view_enabled("randomscalez.textfield",
                             open && (scene_object.flags & scene_object_flags::RANDOM_SCALE_Z) != 0 && (scene_object.flags & UNIFORM_RANDOM_SCALE_FLAG) == 0);
    window->set_view_enabled("allowscale.checkbox", open);
    window->set_view_enabled("customuniformscale.checkbox", open && (scene_object.flags & scene_object_flags::FORCE_UNIFORM_SCALE) == 0);
    window->set_view_enabled("material.list", open);
    auto material_list = window->find_list_view("material.list");
    auto material_removable = false;
    auto material_selectable = false;
    auto material_editable = false;
    if (material_list.get() != nullptr) {
        auto const selected = material_list->selected_index();
        if (selected >= 0 && static_cast<std::size_t>(selected) < materials.size()) {
            auto const& material = materials[static_cast<std::size_t>(selected)];
            material_removable = !material.path.text.empty();
            if (material.user_defined) {
                material_selectable = true;
                material_editable = material.path.text.empty() || material.path.is_file_system_path();
            }
        }
    }
    window->set_view_enabled("removematerial.button", open && material_removable);
    window->set_view_enabled("selectmaterial.button", open && material_selectable);
    window->set_view_enabled("editmaterial.button", open && material_editable);
    window->set_view_enabled("rescanmaterials.button", open);
    window->set_view_enabled("light.list", open);
    auto light_list = window->find_list_view("light.list");
    material_list = {};
    auto const light_selected = selection_made(light_list);
    window->set_view_enabled("addlight.button", paths_editable);
    auto const light_editable = open && light_selected;
    window->set_view_enabled("removelight.button", light_editable);
    window->set_view_enabled("lightsettings.button", light_editable);
    window->set_view_enabled("duplicatelight.button", light_editable);
    window->set_view_enabled("lod.list", open);
    auto lod_list = window->find_list_view("lod.list");
    light_list = {};
    auto const lod_selected = selection_made(lod_list);
    window->set_view_enabled("addlod.button", open && base_present && scene_object.lods.size() < SceneObjectData::MAX_LODS);
    auto const lod_editable = open && lod_selected;
    window->set_view_enabled("removelod.button", lod_editable);
    window->set_view_enabled("lodsetting.button", lod_editable);
    window->set_view_enabled("clip.list", open);
    auto clip_list = window->find_list_view("clip.list");
    lod_list = {};
    auto const clip_selected = selection_made(clip_list);
    window->set_view_enabled("addclip.button", open);
    auto const clip_editable = open && clip_selected;
    window->set_view_enabled("removeclip.button", clip_editable);
    window->set_view_enabled("clipsetting.button", clip_editable);
    clip_list = {};
    updating_controls = false;
}

namespace {
constexpr std::uint32_t RANDOM_SCALE_AXES_MASK = scene_object_flags::RANDOM_SCALE_Y | scene_object_flags::RANDOM_SCALE_Z;
}

void NL2SCOEditorWindow::set_flag(std::uint32_t& flags, std::uint32_t bit, bool value) {
    flags = (flags & ~bit) | (value ? bit : 0);
}

bool NL2SCOEditorWindow::finish_with_rebuild() {
    rebuild_controls();
    return true;
}

bool NL2SCOEditorWindow::clear_and_transfer(float& value, char const* name) {
    value = 0.0f;
    transfer_data(false, name);
    return finish_with_rebuild();
}

bool NL2SCOEditorWindow::handle_boolean_changed(engine::gui::GUIObject* source, bool checked) {
    auto& data = scene_object;
    auto& flags = data.flags;
    auto* const view = this;
    if (source->has_identifier("autoplant.checkbox")) {
        set_flag(flags, scene_object_flags::AUTOPLANT, checked);
        if (checked) {
            return finish_with_rebuild();
        }
        data.autoplant_spacing_distance = 1.0f;
        data.autoplant_spacing_jitter = 0.0f;
        data.autoplant_max_distance_variation = 0.0f;
        transfer_data(false, "autoplantspacing.textfield");
        transfer_data(false, "autoplantspacingjitter.textfield");
        transfer_data(false, "autoplantmaxdistvariation.textfield");
        return finish_with_rebuild();
    }
    if (source->has_identifier("allowscale.checkbox")) {
        set_flag(flags, scene_object_flags::ALLOW_SCALE, checked);
        if (checked) {
            return finish_with_rebuild();
        }
        flags &= ~scene_object_flags::CUSTOM_UNIFORM_SCALE;
        transfer_data(false, "customuniformscale.checkbox");
        return finish_with_rebuild();
    }
    if (source->has_identifier("uniformrandomscale.checkbox")) {
        set_flag(flags, scene_object_flags::UNIFORM_RANDOM_SCALE, checked);
        if (!checked) {
            return finish_with_rebuild();
        }
        transfer_data(false, "randomscalex.checkbox");
        set_flag(flags, RANDOM_SCALE_AXES_MASK, (flags & scene_object_flags::RANDOM_SCALE_X) != 0);
        transfer_data(false, "randomscaley.checkbox");
        transfer_data(false, "randomscalez.checkbox");
        auto const variation = (flags & scene_object_flags::RANDOM_SCALE_X) != 0 ? data.random_scale_variation.x : 0.0f;
        data.random_scale_variation.y = variation;
        data.random_scale_variation.z = variation;
        transfer_data(false, "randomscaley.textfield");
        transfer_data(false, "randomscalez.textfield");
        return finish_with_rebuild();
    }
    if (source->has_identifier("randomscalex.checkbox")) {
        auto const was_uniform = (flags & scene_object_flags::UNIFORM_RANDOM_SCALE) != 0;
        set_flag(flags, scene_object_flags::RANDOM_SCALE_X, checked);
        if (was_uniform) {
            set_flag(flags, RANDOM_SCALE_AXES_MASK, checked);
            transfer_data(false, "randomscaley.checkbox");
            transfer_data(false, "randomscalez.checkbox");
        }
        if ((flags & scene_object_flags::RANDOM_SCALE_X) != 0) {
            rebuild_controls();
            return false;
        }
        data.random_scale_variation.x = 0.0f;
        if ((flags & scene_object_flags::UNIFORM_RANDOM_SCALE) != 0) {
            data.random_scale_variation.y = 0.0f;
            data.random_scale_variation.z = 0.0f;
            transfer_data(false, "randomscaley.textfield");
            transfer_data(false, "randomscalez.textfield");
        }
        transfer_data(false, "randomscalex.textfield");
        rebuild_controls();
        return false;
    }
    if (source->has_identifier("randomscaley.checkbox")) {
        set_flag(flags, scene_object_flags::RANDOM_SCALE_Y, checked);
        if (checked) {
            return finish_with_rebuild();
        }
        return clear_and_transfer(data.random_scale_variation.y, "randomscaley.textfield");
    }
    if (source->has_identifier("randomscalez.checkbox")) {
        set_flag(flags, scene_object_flags::RANDOM_SCALE_Z, checked);
        if (checked) {
            return finish_with_rebuild();
        }
        return clear_and_transfer(data.random_scale_variation.z, "randomscalez.textfield");
    }
    if (source->has_identifier("randomrotx.checkbox")) {
        set_flag(flags, scene_object_flags::RANDOM_ROTATION_X, checked);
        if (checked) {
            return finish_with_rebuild();
        }
        return clear_and_transfer(data.random_rotation_variation.x, "randomrotx.textfield");
    }
    if (source->has_identifier("randomroty.checkbox")) {
        set_flag(flags, scene_object_flags::RANDOM_ROTATION_Y, checked);
        if (checked) {
            return finish_with_rebuild();
        }
        return clear_and_transfer(data.random_rotation_variation.y, "randomroty.textfield");
    }
    if (source->has_identifier("randomrotz.checkbox")) {
        set_flag(flags, scene_object_flags::RANDOM_ROTATION_Z, checked);
        if (checked) {
            return finish_with_rebuild();
        }
        return clear_and_transfer(data.random_rotation_variation.z, "randomrotz.textfield");
    }
    if (source->has_identifier("adjustterrainslope.checkbox")) {
        set_flag(flags, scene_object_flags::ADJUST_TERRAIN_SLOPE, checked);
        if (!checked) {
            return finish_with_rebuild();
        }
        flags &= ~scene_object_flags::RANDOM_ROTATION_X;
        transfer_data(false, "randomrotx.checkbox");
        flags &= ~scene_object_flags::RANDOM_ROTATION_Z;
        transfer_data(false, "randomrotz.checkbox");
        data.random_rotation_variation.x = 0.0f;
        transfer_data(false, "randomrotx.textfield");
        return clear_and_transfer(data.random_rotation_variation.z, "randomrotz.textfield");
    }
    if (source->has_identifier("worldentity.checkbox")) {
        set_flag(flags, scene_object_flags::world_entity, checked);
        data.scripts.update_script_buttons(view, base_path, !checked);
        data.scripts.update_parameter_buttons(view, base_path, (flags & scene_object_flags::world_entity) == 0);
        return finish_with_rebuild();
    }
    if (source->has_identifier("playkeyframes.checkbox")) {
        set_flag(flags, scene_object_flags::PLAY_KEYFRAME_LOOP, checked);
        view->set_view_enabled("randomkeyframeoffset.checkbox", checked);
        if ((flags & scene_object_flags::PLAY_KEYFRAME_LOOP) != 0) {
            return true;
        }
        view->set_view_boolean("randomkeyframeoffset.checkbox", false);
        flags &= ~scene_object_flags::RANDOM_KEYFRAME_START;
        return true;
    }
    if (source->has_identifier("randomkeyframeoffset.checkbox")) {
        set_flag(flags, scene_object_flags::RANDOM_KEYFRAME_START, checked);
        return true;
    }
    if (source->has_identifier("skinning.checkbox")) {
        if (developer_mode()) {
            set_flag(flags, scene_object_flags::skinning, checked);
        }
        return true;
    }
    if (source->has_identifier("force3dssmoothing.checkbox")) {
        set_flag(flags, scene_object_flags::FORCE_3DS_SMOOTHING, checked);
        return true;
    }
    return false;
}

bool NL2SCOEditorWindow::handle_selection_changed(engine::gui::GUIObject* source) {
    auto& data = scene_object;
    auto const keeps_selection = (data.flags & scene_object_flags::world_entity) == 0;
    if (source->has_identifier("scripts.list")) {
        data.scripts.update_script_buttons(this, base_path, keeps_selection);
        return true;
    }
    if (source->has_identifier("scriptparameter.list")) {
        data.scripts.update_parameter_buttons(this, base_path, keeps_selection);
        return true;
    }
    if (source->has_identifier("lod.list") || source->has_identifier("clip.list") || source->has_identifier("light.list") ||
        source->has_identifier("material.list") || source->has_identifier("usertexture.list") || source->has_identifier("usercolor.list")) {
        return finish_with_rebuild();
    }
    return false;
}

bool NL2SCOEditorWindow::handle_item_double_clicked(engine::gui::GUIObject* source, std::int32_t index) {
    if (source->has_identifier("material.list")) {
        edit_material_at(index);
        return true;
    }
    if (source->has_identifier("light.list")) {
        light_settings();
        return true;
    }
    if (source->has_identifier("clip.list")) {
        clip_settings();
        return true;
    }
    if (source->has_identifier("lod.list")) {
        lod_settings();
        return true;
    }
    if (source->has_identifier("scripts.list")) {
        edit_script_settings();
        return true;
    }
    if (source->has_identifier("scriptparameter.list")) {
        edit_script_parameter();
        return true;
    }
    if (source->has_identifier("usertexture.list")) {
        user_texture_settings();
        return true;
    }
    if (source->has_identifier("usercolor.list")) {
        user_color_settings();
        return true;
    }
    return false;
}

bool NL2SCOEditorWindow::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    using engine::gui::ViewEvent;
    switch (static_cast<ViewEvent>(data->type)) {
    case ViewEvent::boolean_value_changed:
        mark_modified_if_open();
        return handle_boolean_changed(source, data->argument != 0);
    case ViewEvent::integer_value_changed:
    case ViewEvent::numeric_value_changed:
    case ViewEvent::string_value_changed:
        mark_modified_if_open();
        return false;
    case ViewEvent::selection_changed:
        return handle_selection_changed(source);
    case ViewEvent::item_double_clicked:
        return handle_item_double_clicked(source, data->argument);
    case ViewEvent::edit_committed:
        if (source->has_identifier("modelpath.textfield") || source->has_identifier("contentpath.textfield")) {
            rescan_materials = true;
            mark_modified_if_open();
            rebuild_controls();
        }
        return false;
    case ViewEvent::foreground_color_changed:
        if (engine::starts_with(source->identifier.c_str(), "usercolor") && engine::ends_with(source->identifier, ".color")) {
            mark_modified_if_open();
        }
        return false;
    default:
        return false;
    }
}

bool NL2SCOEditorWindow::handle_window_event(engine::gui::Window* source, engine::gui::WindowEvent type, std::int32_t argument,
                                             engine::gui::Variant const* first, engine::gui::Variant const* second) {
    if (type == engine::gui::WindowEvent::close_requested) {
        close_file();
    }
    auto const first_copy = *first;
    auto const second_copy = *second;
    return Dialog::handle_window_event(source, type, argument, &first_copy, &second_copy);
}

void NL2SCOEditorWindow::exchange_flag_bit(engine::gui::DataExchange* exchange, char const* name, std::uint32_t& flags, std::uint32_t bit) {
    auto value = (flags & bit) != 0;
    exchange->check_box(name, &value);
    flags = (flags & ~bit) | (static_cast<std::uint32_t>(value) * bit);
}

void NL2SCOEditorWindow::exchange_length(engine::gui::DataExchange* exchange, char const* name, float* value) {
    exchange->converted_float(name, value, unit_system().get()->distance_converter());
}

void NL2SCOEditorWindow::exchange_data(engine::gui::DataExchange* exchange) {
    using namespace engine::gui;
    auto& flags = scene_object.flags;
    exchange->string("description.textfield", &scene_object.description, true);
    exchange->string("defaultinstancename.textfield", &scene_object.default_instance_name, true);
    exchange->string("uniqueidentifier.textfield", &scene_object.unique_identifier, true);
    exchange->path("path.textfield", &loaded_path);
    exchange->set_label_text("autoplantspacingdistunit.label", unit_system().get()->length_unit_name());
    exchange_flag_bit(exchange, "autoplant.checkbox", flags, scene_object_flags::AUTOPLANT);
    exchange_length(exchange, "autoplantspacing.textfield", &scene_object.autoplant_spacing_distance);
    exchange->validate_number_range_effect("autoplantspacing.textfield", unit_system().get()->length_to_unit(0.1f),
                                 unit_system().get()->length_to_unit(1000.0));
    exchange->float_value("autoplantspacingjitter.textfield", &scene_object.autoplant_spacing_jitter);
    exchange->validate_number_range_effect("autoplantspacingjitter.textfield", 0.0, 1.0);
    exchange->float_value("autoplantmaxdistvariation.textfield", &scene_object.autoplant_max_distance_variation);
    exchange->validate_number_range_effect("autoplantmaxdistvariation.textfield", 0.0, 1.0);
    auto model_path_flags = engine::gui::PathFieldFlag::validated;
    if (file_open && choosing_file) {
        model_path_flags |= engine::gui::PathFieldFlag::forbids_blank;
    }
    exchange->path("modelpath.textfield", base_path, &scene_object.model_path, model_path_flags);
    auto const preview_path_flags = engine::gui::PathFieldFlag::validated;
    exchange->path("previewpath.textfield", base_path, &scene_object.preview_path, preview_path_flags);
    auto const content_path_flags = engine::gui::PathFieldFlag::validated;
    exchange->path("contentpath.textfield", base_path, &scene_object.content_path, content_path_flags);
    exchange_flag_bit(exchange, "lockonterrain.checkbox", flags, scene_object_flags::LOCK_ON_TERRAIN);
    exchange->set_label_text("baseoffsetxunit.label", unit_system().get()->length_unit_name());
    exchange->set_label_text("baseoffsetyunit.label", unit_system().get()->length_unit_name());
    exchange->set_label_text("baseoffsetzunit.label", unit_system().get()->length_unit_name());
    exchange_length(exchange, "baseoffsetx.textfield", &scene_object.base_offset.x);
    exchange_length(exchange, "baseoffsety.textfield", &scene_object.base_offset.y);
    exchange_length(exchange, "baseoffsetz.textfield", &scene_object.base_offset.z);
    exchange_flag_bit(exchange, "adjustterrainslope.checkbox", flags, scene_object_flags::ADJUST_TERRAIN_SLOPE);
    exchange_flag_bit(exchange, "hiderot.checkbox", flags, scene_object_flags::HIDE_ROTATION);
    exchange_flag_bit(exchange, "allowrotation.checkbox", flags, scene_object_flags::ALLOW_ROTATION);
    exchange_flag_bit(exchange, "allowscale.checkbox", flags, scene_object_flags::ALLOW_SCALE);
    exchange_flag_bit(exchange, "customuniformscale.checkbox", flags, scene_object_flags::CUSTOM_UNIFORM_SCALE);
    exchange_flag_bit(exchange, "modelfileoriginpivot.checkbox", flags, scene_object_flags::use_mesh_origin_as_pivot);
    exchange->float_value("baserotx.textfield", &scene_object.base_rotation.x);
    exchange->float_value("baseroty.textfield", &scene_object.base_rotation.y);
    exchange->float_value("baserotz.textfield", &scene_object.base_rotation.z);
    exchange->float_value("randomrotx.textfield", &scene_object.random_rotation_variation.x);
    exchange->float_value("randomroty.textfield", &scene_object.random_rotation_variation.y);
    exchange->float_value("randomrotz.textfield", &scene_object.random_rotation_variation.z);
    exchange_flag_bit(exchange, "randomrotx.checkbox", flags, scene_object_flags::RANDOM_ROTATION_X);
    exchange_flag_bit(exchange, "randomroty.checkbox", flags, scene_object_flags::RANDOM_ROTATION_Y);
    exchange_flag_bit(exchange, "randomrotz.checkbox", flags, scene_object_flags::RANDOM_ROTATION_Z);
    exchange->float_value("basescalex.textfield", &scene_object.base_scale.x);
    exchange->float_value("basescaley.textfield", &scene_object.base_scale.y);
    exchange->float_value("basescalez.textfield", &scene_object.base_scale.z);
    exchange->validate_not_zero_effect("basescalex.textfield");
    exchange->validate_not_zero_effect("basescaley.textfield");
    exchange->validate_not_zero_effect("basescalez.textfield");
    exchange_flag_bit(exchange, "randomscalex.checkbox", flags, scene_object_flags::RANDOM_SCALE_X);
    exchange_flag_bit(exchange, "randomscaley.checkbox", flags, scene_object_flags::RANDOM_SCALE_Y);
    exchange_flag_bit(exchange, "randomscalez.checkbox", flags, scene_object_flags::RANDOM_SCALE_Z);
    exchange_flag_bit(exchange, "uniformrandomscale.checkbox", flags, scene_object_flags::UNIFORM_RANDOM_SCALE);
    exchange->float_value("randomscalex.textfield", &scene_object.random_scale_variation.x);
    exchange->float_value("randomscaley.textfield", &scene_object.random_scale_variation.y);
    exchange->float_value("randomscalez.textfield", &scene_object.random_scale_variation.z);
    validate_sign_effect(exchange, "randomscalex.textfield", true);
    validate_sign_effect(exchange, "randomscaley.textfield", true);
    validate_sign_effect(exchange, "randomscalez.textfield", true);
    exchange_flag_bit(exchange, "worldentity.checkbox", flags, scene_object_flags::world_entity);
    exchange_flag_bit(exchange, "force3dssmoothing.checkbox", flags, scene_object_flags::FORCE_3DS_SMOOTHING);
    exchange_flag_bit(exchange, "playkeyframes.checkbox", flags, scene_object_flags::PLAY_KEYFRAME_LOOP);
    exchange_flag_bit(exchange, "randomkeyframeoffset.checkbox", flags, scene_object_flags::RANDOM_KEYFRAME_START);
    if (developer_mode()) {
        exchange_flag_bit(exchange, "skinning.checkbox", flags, scene_object_flags::skinning);
    }
    exchange_flag_bit(exchange, "privateprototype.checkbox", flags, scene_object_flags::PRIVATE_OBJECT);
}

namespace {
constexpr std::size_t MAXIMUM_FILE_NAME_TITLE_LENGTH = 0x38;

constexpr std::int32_t SCENE_OBJECT_FILE_FORMATS = 1;

constexpr std::int32_t job_message_level = 10;
}

bool NL2SCOEditorWindow::has_local_path(engine::FilePath const& path) {
    return !path.text.empty() && path.is_file_system_path();
}

MultiBrowserDialog* NL2SCOEditorWindow::open_park_scene_object_browser(engine::FilePath const& park) {
    auto const has_park = !park.text.empty();
    return open_scene_object_browser(has_park ? "Park" : nullptr, park, has_park, true);
}

bool NL2SCOEditorWindow::choose_model_path() {
    std::vector<engine::FilePath> chosen;
    engine::FilePath start;
    if (base_path.is_file_system_path()) {
        get_view_path("modelpath.textfield", base_path, &start);
        if (start.text.empty()) {
            start.assign(base_path);
            start.append_component("model.3ds");
        }
    }
    auto const flags = engine::gui::FileDialogFlag::open | engine::gui::FileDialogFlag::restrict_to_start_path;
    std :: int32_t formats = -2;
    auto const filter = scene_object_file_filter(&formats);
    auto const result = choose_files(&flags, "Select 3D Model File", nullptr, nullptr, &start, filter.c_str(), &chosen, nullptr);
    if (result == engine::gui::DialogResult::accepted) {
        set_view_path("modelpath.textfield", base_path, chosen.front(), false, false);
        rescan_materials = true;
        rebuild_controls();
    }
    return result == engine::gui::DialogResult::accepted;
}

NL2SCOEditorWindow::NL2SCOEditorWindow() {
    engine::FilePath const layout_path("base:data/gui/editor/scenery/nl2scoeditorwindow.xml");
    load_path(layout_path, false);
    MenuShortcut{.key = 'n', .modifier = engine::KeyCode::command}.assign_with_hint(*this, "new.button");
    MenuShortcut{.key = 'o', .modifier = engine::KeyCode::command}.assign_with_hint(*this, "open.button");
    MenuShortcut{.key = 's', .modifier = engine::KeyCode::command}.assign_with_hint(*this, "save.button");
    rebuild_controls();
}

NL2SCOEditorWindow::~NL2SCOEditorWindow() = default;

void NL2SCOEditorWindow::help_requested() {
    HelpBrowser::open_page("pages/nl2scoeditor.html");
}

void NL2SCOEditorWindow::update_controls() {
    Dialog::update_controls();
    update_title();
    rebuild_controls();
}

void NL2SCOEditorWindow::update_title() {
    auto* const window = this;
    if (loaded_path.text.empty()) {
        window->set_title_text(file_open ? "NL2SCO Editor - New" : "NL2SCO Editor");
        return;
    }
    std::string name;
    loaded_path.get_text(name);
    if (name.size() >= MAXIMUM_FILE_NAME_TITLE_LENGTH) {
        engine::FilePath file_name;
        loaded_path.get_file_name(file_name.text);
        file_name.get_text(name);
    }
    std::string title = "NL2SCO Editor - ";
    title.append(name.data(), name.size());
    if (modified) {
        title.append("*");
    }
    window->set_title(title);
}

void NL2SCOEditorWindow::load(engine::FilePath const& path) {
    engine::JobState job;
    auto opened = scene_object.load(job, path, developer_mode());
    if (opened && (scene_object.flags & scene_object_flags::PRIVATE_OBJECT) != 0) {
        auto const buttons = engine::gui::MessageDialogFlag::ok | engine::gui::MessageDialogFlag::info_icon;
        engine::gui::MessageDialog::show_modal("Scene Object", "This object is internal or uses experimental or prototype options and cannot be opened or edited", &buttons);
        opened = false;
    }
    if (opened) {
        loaded_path.assign(path);
        loaded_path.get_directory(base_path);
        file_open = true;
    } else {
        scene_object.reset();
        loaded_path.clear();
        base_path.clear();
        file_open = false;
    }
    model_material_names.clear();
    rescan_materials = true;
    transfer_data(false, nullptr);
    rebuild_controls();
    modified = false;
    update_title();
    engine::show_job_messages(&job, job_message_level);
}

void NL2SCOEditorWindow::open_file() {
    std::vector<engine::FilePath> selected;
    auto const park = park_file_path();
    auto* const browser = open_park_scene_object_browser(park);
    if (browser->run(&selected, false) == engine::gui::DialogResult::accepted) {
        load(*selected.data());
    }
}

void NL2SCOEditorWindow::save() {
    choosing_file = true;
    auto const transferred = transfer_data(true, nullptr);
    choosing_file = false;
    if (!transferred) {
        return;
    }
    engine::JobState job;
    if (scene_object.save(job, loaded_path)) {
        {
            auto const park = park_file_path();
            auto* const browser = open_park_scene_object_browser(park);
            browser->add_recent_path(loaded_path);
            modified = false;
            update_title();
        }
    }
    engine::show_job_messages(&job, job_message_level);
}

void NL2SCOEditorWindow::save_as() {
    engine::FilePath chosen;
    engine::FilePath start;
    if (has_local_path(loaded_path)) {
        start.assign(loaded_path);
    }
    auto formats = SCENE_OBJECT_FILE_FORMATS;
    auto const filter = scene_object_file_filter(&formats);
    if (!choose_file("Save As NL2SCO File", ".nl2sco", "nolimits::browsescenery", &start, filter.c_str(), &chosen, nullptr)) {
        return;
    }
    loaded_path.assign(chosen);
    loaded_path.get_directory(base_path);
    update_title();
    transfer_data(false, nullptr);
    rebuild_controls();
    save();
}

void NL2SCOEditorWindow::create_new() {
    scene_object.reset();
    loaded_path.clear();
    base_path.clear();
    model_material_names.clear();
    rescan_materials = true;
    file_open = false;
    engine::FilePath chosen;
    engine::FilePath start = park_file_path();
    if (!start.text.empty()) {
        start.append_component("New.nl2sco");
    }
    auto formats = SCENE_OBJECT_FILE_FORMATS;
    auto const filter = scene_object_file_filter(&formats);
    auto const accepted = choose_file("Set NL2SCO File", ".nl2sco", "nolimits::browsescenery", &start, filter.c_str(), &chosen, nullptr);
    if (accepted) {
        loaded_path.assign(chosen);
        loaded_path.get_directory(base_path);
        if (choose_model_path()) {
            file_open = true;
        } else {
            loaded_path.clear();
            base_path.clear();
        }
    }
    if (!file_open) {
        return;
    }
    transfer_data(false, nullptr);
    rebuild_controls();
    modified = false;
    update_title();
    save();
}

void NL2SCOEditorWindow::close_file() {
    if (modified && has_local_path(loaded_path)) {
        auto const buttons = engine::gui::MessageDialogFlag::yes_no | engine::gui::MessageDialogFlag::question_icon;
        auto const answer = engine::gui::MessageDialog::show_modal("Save changes?", "The file has changed since the last save. Save now?", &buttons);
        if (answer == engine::gui::DialogResult::answered_yes) {
            save();
        }
    }
    scene_object.reset();
    loaded_path.clear();
    base_path.clear();
    model_material_names.clear();
    rescan_materials = false;
    file_open = false;
    transfer_data(false, nullptr);
    rebuild_controls();
    modified = false;
    update_title();
}

void NL2SCOEditorWindow::browse_model_path() {
    choose_model_path();
}

void NL2SCOEditorWindow::browse_preview() {
    std::vector<engine::FilePath> chosen;
    engine::FilePath start;
    if (base_path.is_file_system_path()) {
        get_view_path("previewpath.textfield", base_path, &start);
        if (start.text.empty()) {
            start.assign(base_path);
            start.append_component("preview.jpg");
        }
    }
    engine::IntrusivePointer<engine::gui::BitmapPreviewLoader> const loader{new engine::gui::BitmapPreviewLoader(true)};
    auto const filter = bitmap_file_filter(false);
    engine::gui::FileDialogFlag const flags{};
    if (choose_existing_files("Select Preview File", nullptr, nullptr, &start, filter, &chosen, loader.get(), &flags)) {
        set_view_path("previewpath.textfield", base_path, chosen.front(), false, false);
    }
}

void NL2SCOEditorWindow::browse_content_path() {
    engine::FilePath start;
    if (base_path.is_file_system_path()) {
        get_view_path("contentpath.textfield", base_path, &start);
        if (start.text.empty()) {
            start.assign(base_path);
        }
    }
    engine::FilePath chosen;
    if (!choose_folder_dialog("Select Content Path", nullptr, &start, &chosen)) {
        return;
    }
    set_view_path("contentpath.textfield", base_path, chosen, false, false);
    rescan_materials = true;
    mark_modified_if_open();
    rebuild_controls();
}

namespace {
constexpr std::int32_t MAXIMUM_USER_ENTRIES = 0x10;
}

void NL2SCOEditorWindow::select_and_layout(engine::gui::ListView& list, std::int32_t selected) {
    if (selected >= 0 && selected < static_cast<std::int32_t>(list.items.size())) {
        list.set_selected_index(selected, false);
    }
    list.layout();
}

std::int32_t NL2SCOEditorWindow::keep_selection_below(std::int32_t selected, std::int32_t count) {
    return selected < count ? selected : -1;
}

void NL2SCOEditorWindow::fill_lod_list() {
    IgnoredModificationsScope const ignored_modifications(ignore_modifications);
    engine::FilePath relative;
    auto list = find_list_view("lod.list");
    if (list.get() == nullptr) {
        return;
    }
    auto const selected = list->selected_index();
    list->clear_items(false);
    for (auto const& lod : scene_object.lods) {
        base_path.relative_path_via_original(lod.path, relative);
        std::string path_text;
        relative.get_text(path_text);
        std::string text;
        engine::format_text(text, "'%s' at %g %s", path_text.c_str(), unit_system().get()->length_to_unit(lod.distance),
                          unit_system().get()->length_unit_name());
        list->add_text_item(text.c_str(), false);
    }
    select_and_layout(*list.get(), selected);
}

void NL2SCOEditorWindow::fill_clip_list() {
    IgnoredModificationsScope const ignored_modifications(ignore_modifications);
    auto list = find_list_view("clip.list");
    if (list.get() == nullptr) {
        return;
    }
    auto const selected = list->selected_index();
    list->clear_items(false);
    auto const names = model_object_names(&scene_object.model_path);
    for (auto const& clip : scene_object.clips) {
        std::string text;
        if (clip.whole_model != 0) {
            engine::format_text(text, "Clip all %s at %g %s", names.plural, unit_system().get()->length_to_unit(clip.distance),
                              unit_system().get()->length_unit_name());
        } else {
            engine::format_text(text, "Clip %s with name '%s' at %g %s", names.singular, clip.mesh.c_str(),
                              unit_system().get()->length_to_unit(clip.distance), unit_system().get()->length_unit_name());
        }
        list->add_text_item(text.c_str(), false);
    }
    select_and_layout(*list.get(), selected);
}

void NL2SCOEditorWindow::fill_light_list() {
    IgnoredModificationsScope const ignored_modifications(ignore_modifications);
    std::string text;
    auto list = find_list_view("light.list");
    if (list.get() == nullptr) {
        return;
    }
    auto const selected = list->selected_index();
    list->clear_items(false);
    for (auto const& light : scene_object.light_sources) {
        text.clear();
        if (light.is_spot) {
            if (!text.empty()) {
                text.push_back(' ');
            }
            text.append("Spot");
        } else {
            if (!text.empty()) {
                text.push_back(' ');
            }
            text.append("Point");
        }
        if (light.effects_only) {
            if (!text.empty()) {
                text.push_back(' ');
            }
            text.append("FXonly");
        }
        if (!light.name.empty()) {
            if (!text.empty()) {
                text.push_back(' ');
            }
            text.push_back('"');
            text.append(light.name.data(), light.name.size());
            text.append("\"");
        } else {
            if (!text.empty()) {
                text.push_back(' ');
            }
            text.append("unnamed");
        }
        list->add_text_item(text.c_str(), false);
    }
    select_and_layout(*list.get(), selected);
}

void NL2SCOEditorWindow::fill_user_texture_list() {
    IgnoredModificationsScope const ignored_modifications(ignore_modifications);
    auto list = find_list_view("usertexture.list");
    if (list.get() == nullptr) {
        return;
    }
    auto selected = list->selected_index();
    auto const active = file_open && (scene_object.flags & WORLD_ENTITY_FLAG) == 0;
    list->clear_items(false);
    std::int32_t count = 0;
    if (active) {
        std::string text;
        for (auto const& slot : scene_object.user_texture_slots) {
            engine::format_text(text, "Index%d: %s", count, slot.label.c_str());
            list->add_text_item(text.c_str(), false);
            ++count;
        }
    }
    selected = keep_selection_below(selected, count);
    list->set_selected_index(selected, false);
    list->layout();
    set_view_enabled("addusertexture.button", active && static_cast<std::uint32_t>(count) < MAXIMUM_USER_ENTRIES);
    auto const editable = active && selected >= 0 && selected < count;
    set_view_enabled("removeusertexture.button", editable);
    set_view_enabled("usertexturesettings.button", editable);
}

void NL2SCOEditorWindow::fill_user_color_list() {
    IgnoredModificationsScope const ignored_modifications(ignore_modifications);
    auto list = find_list_view("usercolor.list");
    if (list.get() == nullptr) {
        return;
    }
    auto selected = list->selected_index();
    auto const active = file_open && (scene_object.flags & WORLD_ENTITY_FLAG) == 0;
    list->clear_items(false);
    std::int32_t count = 0;
    if (active) {
        std::int32_t last = -1;
        std::string text;
        for (std::int32_t index = 0; index != MAXIMUM_USER_ENTRIES; ++index) {
            auto const* const found = scene_object.user_color(index);
            if (found == nullptr) {
                continue;
            }
            auto const& color = *found;
            for (auto gap = last + 1; index > last + 1 && gap != index; ++gap) {
                engine::format_text(text, "Entity%d: <disabled>", gap);
                list->add_text_item(text.c_str(), false);
                ++count;
            }
            engine::format_text(text, "Entity%d: ", index);
            if (!color.label.empty()) {
                text.append(color.label.data(), color.label.size());
            } else {
                text.append("Unnamed Color");
            }
            list->add_text_item(text.c_str(), false);
            ++count;
            last = index;
        }
    }
    selected = keep_selection_below(selected, count);
    list->set_selected_index(selected, false);
    list->layout();
    set_view_enabled("addusercolor.button", active && count < MAXIMUM_USER_ENTRIES);
    auto const editable = active && selected >= 0 && selected < count;
    set_view_enabled("removeusercolor.button",
                     editable && scene_object.user_color(selected) != nullptr);
    set_view_enabled("usercolorsettings.button", editable);
}

namespace {
constexpr std::size_t MAXIMUM_LIGHT_SOURCE_COUNT = 0x7ffffffd;
}

NL2SCOLightDialog* NL2SCOEditorWindow::create_light_dialog() {
    return new NL2SCOLightDialog(&base_path, &scene_object.content_path, &scene_object.model_path);
}

void NL2SCOEditorWindow::add_light() {
    if (!transfer_data(true, "modelpath.textfield")) {
        return;
    }
    if (!transfer_data(true, "contentpath.textfield")) {
        return;
    }
    engine::IntrusivePointer<NL2SCOLightDialog> const sub_dialog{create_light_dialog()};
    if (sub_dialog->run_modal() == engine::gui::DialogResult::accepted) {
        scene_object.light_sources.push_back(sub_dialog->light);
        mark_modified_if_open();
    }
    rebuild_controls();
}

void NL2SCOEditorWindow::light_settings() {
    if (!transfer_data(true, "modelpath.textfield")) {
        return;
    }
    if (!transfer_data(true, "contentpath.textfield")) {
        return;
    }
    auto const list = find_list_view("light.list");
    if (list.get() != nullptr) {
        auto const selected = list->selected_index();
        auto& light_sources = scene_object.light_sources;
        if (selected >= 0 && light_sources.size() > static_cast<std::uint32_t>(selected)) {
            engine::IntrusivePointer<NL2SCOLightDialog> const sub_dialog{create_light_dialog()};
            sub_dialog->light = light_sources[static_cast<std::uint32_t>(selected)];
            if (sub_dialog->run_modal() == engine::gui::DialogResult::accepted) {
                light_sources[static_cast<std::uint32_t>(selected)] = sub_dialog->light;
                mark_modified_if_open();
            }
        }
    }
    rebuild_controls();
}

void NL2SCOEditorWindow::duplicate_light() {
    auto const list = find_list_view("light.list");
    if (list.get() != nullptr && scene_object.light_sources.size() <= MAXIMUM_LIGHT_SOURCE_COUNT) {
        auto const selected = list->selected_index();
        auto& light_sources = scene_object.light_sources;
        if (selected >= 0 && light_sources.size() > static_cast<std::uint32_t>(selected)) {
            SceneObjectLightSource const copy = light_sources[static_cast<std::uint32_t>(selected)];
            light_sources.insert(light_sources.begin() + selected + 1, copy);
            mark_modified_if_open();
        }
    }
    rebuild_controls();
}

namespace {
constexpr std::size_t MAXIMUM_USER_TEXTURES = 0xf;

template <typename Element>
bool index_within(std::int32_t selected, std::vector<Element> const& elements) {
    return selected >= 0 && static_cast<std::size_t>(selected) < elements.size();
}
}

void NL2SCOEditorWindow::generate_new_unique_identifier() {
    auto const identifier = generate_unique_identifier();
    set_view_string("uniqueidentifier.textfield", identifier.c_str());
    mark_modified_if_open();
    rebuild_controls();
}

void NL2SCOEditorWindow::add_user_texture() {
    if (!file_open) {
        return;
    }
    auto& slots = scene_object.user_texture_slots;
    if (slots.size() > MAXIMUM_USER_TEXTURES) {
        return;
    }
    SceneObjectUserTextureSlot slot;
    slot.label.assign("User Texture");
    slot.path = engine::FilePath("intern:data/textures/fx/black.png");
    slots.push_back(slot);
    rebuild_controls();
}

void NL2SCOEditorWindow::remove_user_texture() {
    auto const list = find_list_view("usertexture.list");
    if (list.get() == nullptr) {
        return;
    }
    auto const selected = list->selected_index();
    auto& slots = scene_object.user_texture_slots;
    if (index_within(selected, slots)) {
        slots.erase(slots.begin() + selected);
        rebuild_controls();
    }
}

void NL2SCOEditorWindow::add_user_color() {
    std::int32_t last = -1;
    for (std::int32_t slot = 0; slot != MAXIMUM_USER_ENTRIES; ++slot) {
        if (scene_object.user_color(slot) != nullptr) {
            last = slot;
        }
    }
    if (last > MAXIMUM_USER_ENTRIES - 2) {
        return;
    }
    if (scene_object.add_user_color(last + 1) == nullptr) {
        return;
    }
    rebuild_controls();
}

void NL2SCOEditorWindow::remove_user_color() {
    auto const list = find_list_view("usercolor.list");
    if (list.get() == nullptr) {
        return;
    }
    auto const selected = list->selected_index();
    if (static_cast<std::uint32_t>(selected) >= static_cast<std::uint32_t>(MAXIMUM_USER_ENTRIES)) {
        return;
    }
    if (scene_object.remove_user_color(selected)) {
        rebuild_controls();
    }
}

void NL2SCOEditorWindow::remove_lod() {
    auto const list = find_list_view("lod.list");
    if (list.get() != nullptr) {
        auto const selected = list->selected_index();
        auto& lods = scene_object.lods;
        if (index_within(selected, lods)) {
            lods.erase(lods.begin() + selected);
            rescan_materials = true;
        }
        mark_modified_if_open();
    }
    rebuild_controls();
}

void NL2SCOEditorWindow::remove_clip() {
    auto const list = find_list_view("clip.list");
    if (list.get() != nullptr) {
        auto const selected = list->selected_index();
        auto& clips = scene_object.clips;
        if (index_within(selected, clips)) {
            clips.erase(clips.begin() + selected);
            mark_modified_if_open();
        }
    }
    rebuild_controls();
}

void NL2SCOEditorWindow::remove_light() {
    auto const list = find_list_view("light.list");
    if (list.get() != nullptr) {
        auto const selected = list->selected_index();
        auto& light_sources = scene_object.light_sources;
        if (index_within(selected, light_sources)) {
            light_sources.erase(light_sources.begin() + selected);
            mark_modified_if_open();
        }
    }
    rebuild_controls();
}

void NL2SCOEditorWindow::remove_material() {
    auto list = find_list_view("material.list");
    if (list.get() == nullptr) {
        return;
    }
    auto const selected = list->selected_index();
    if (!index_within(selected, materials)) {
        return;
    }
    if (scene_object.files.erase(materials[static_cast<std::size_t>(selected)].name) == 0) {
        return;
    }
    list->set_selected_index(-1, false);
    mark_modified_if_open();
    rebuild_controls();
}

void NL2SCOEditorWindow::user_texture_settings() {
    if (base_path.text.empty() || !file_open || (scene_object.flags & scene_object_flags::world_entity) != 0) {
        return;
    }
    auto const list = find_list_view("usertexture.list");
    if (list.get() == nullptr) {
        return;
    }
    auto const selected = list->selected_index();
    auto& slots = scene_object.user_texture_slots;
    if (!index_within(selected, slots)) {
        return;
    }
    auto* const created = new NL2SCOUserTextureDialog(&base_path);
    engine::IntrusivePointer<NL2SCOUserTextureDialog> const sub_dialog{created};
    auto& slot = slots[static_cast<std::size_t>(selected)];
    created->slot.label = slot.label;
    created->slot.description = slot.description;
    created->slot.path.assign(slot.path);
    if (created->run_modal() == engine::gui::DialogResult::accepted) {
        slot.label = created->slot.label;
        slot.description = created->slot.description;
        slot.path.assign(created->slot.path);
        rebuild_controls();
    }
}

void NL2SCOEditorWindow::user_color_settings() {
    if (base_path.text.empty() || !file_open || (scene_object.flags & scene_object_flags::world_entity) != 0) {
        return;
    }
    auto const list = find_list_view("usercolor.list");
    if (list.get() == nullptr) {
        return;
    }
    auto const selected = list->selected_index();
    if (static_cast<std::uint32_t>(selected) >= static_cast<std::uint32_t>(MAXIMUM_USER_ENTRIES)) {
        return;
    }
    auto* const created = new NL2SCOUserColorDialog();
    engine::IntrusivePointer<NL2SCOUserColorDialog> const sub_dialog{created};
    auto const* const existing = scene_object.user_color(selected);
    created->enabled = existing != nullptr;
    if (existing != nullptr) {
        ASSERT(existing->slot == selected);
        created->color = *existing;
    }
    if (created->run_modal() != engine::gui::DialogResult::accepted) {
        return;
    }
    if (created->enabled == (existing != nullptr)) {
        if (created->enabled) {
            scene_object.assign_user_color(selected, created->color);
        }
    } else if (created->enabled) {
        auto* const added = scene_object.add_user_color(selected);
        if (added != nullptr) {
            ASSERT(added->slot == selected);
            *added = created->color;
            added->slot = selected;
        }
    } else {
        scene_object.remove_user_color(selected);
    }
    rebuild_controls();
}

void NL2SCOEditorWindow::add_lod() {
    auto* const created = new NL2SCOLodDialog(&base_path);
    engine::IntrusivePointer<NL2SCOLodDialog> const sub_dialog{created};
    if (created->run_modal() == engine::gui::DialogResult::accepted) {
        scene_object.lods.push_back(created->lod);
        rescan_materials = true;
        mark_modified_if_open();
    }
    rebuild_controls();
}

void NL2SCOEditorWindow::lod_settings() {
    auto const list = find_list_view("lod.list");
    if (list.get() != nullptr) {
        auto const selected = list->selected_index();
        auto& lods = scene_object.lods;
        if (index_within(selected, lods)) {
            auto* const created = new NL2SCOLodDialog(&base_path);
            engine::IntrusivePointer<NL2SCOLodDialog> const sub_dialog{created};
            auto& lod = lods[static_cast<std::size_t>(selected)];
            created->lod.path.assign(lod.path);
            created->lod.distance = lod.distance;
            created->lod.fade_distance_factor = lod.fade_distance_factor;
            if (created->run_modal() == engine::gui::DialogResult::accepted) {
                lod.path.assign(created->lod.path);
                lod.distance = created->lod.distance;
                lod.fade_distance_factor = created->lod.fade_distance_factor;
                rescan_materials = true;
                mark_modified_if_open();
            }
        }
    }
    rebuild_controls();
}

namespace {
constexpr std::int32_t NO_SELECTION = -1;

struct MaterialOrder {
    bool operator()(ModelMaterial const& left, ModelMaterial const& right) const {
        if (left.user_defined != right.user_defined) {
            return !left.user_defined;
        }
        auto const left_has_path = !left.path.text.empty();
        auto const right_has_path = !right.path.text.empty();
        if (left_has_path != right_has_path) {
            return left_has_path;
        }
        return engine::compare_case_insensitive_utf8(left.name.c_str(), right.name.c_str()) < 0;
    }
};
}

void NL2SCOEditorWindow::scan_model_materials() {
    IgnoredModificationsScope const ignored_modifications(ignore_modifications);
    WaitCursorScope const wait_cursor(engine::gui::is_initialized());
    engine::JobState job;
    engine::SceneLoadOptions options;
    std::vector<engine::FilePath> models;
    engine::FilePath directory;
    engine::FilePath candidate;
    model_material_names.clear();
    models.clear();
    if (!scene_object.model_path.text.empty()) {
        models.push_back(scene_object.model_path);
    }
    for (auto const& lod : scene_object.lods) {
        if (lod.path.text.empty()) {
            continue;
        }
        candidate.assign(lod.path);
        auto const known = std::find_if(models.begin(), models.end(), [&](engine::FilePath const& model) { return model.text == candidate.text; });
        if (known == models.end()) {
            models.push_back(candidate);
        }
    }
    for (auto const& model_file : models) {
        if (!scene_object.content_path.text.empty()) {
            directory.assign(scene_object.content_path);
        } else {
            model_file.get_directory(directory);
        }
        auto loaded = engine::load_scene_model(job, model_file, directory, &options);
        if (loaded.get() == nullptr) {
            continue;
        }
        auto* const model = loaded.get();
        auto const count = static_cast<std::int32_t>(model->material_count());
        for (std::int32_t index = 0; index < count; ++index) {
            auto const* const material = model->material_at(index);
            if (material == nullptr || material->name.empty()) {
                continue;
            }
            auto const known = std::find(model_material_names.begin(), model_material_names.end(), material->name);
            if (known == model_material_names.end()) {
                model_material_names.push_back(material->name);
            }
        }
    }
    std::sort(model_material_names.begin(), model_material_names.end());
}

void NL2SCOEditorWindow::fill_material_list() {
    IgnoredModificationsScope const ignored_modifications(ignore_modifications);
    std::string display;
    std::string path_text;
    engine::FilePath relative;
    materials.clear();
    for (auto const& [key, value] : scene_object.files) {
        bool user_defined = false;
        if (std::find(model_material_names.begin(), model_material_names.end(), key) != model_material_names.end()) {
            user_defined = true;
        }
        if (!value.text.empty() && !engine::File::path_exists(value)) {
            user_defined = false;
        }
        materials.emplace_back(key, value, user_defined);
    }
    for (auto const& name : model_material_names) {
        auto const known = std::find_if(materials.begin(), materials.end(), [&](ModelMaterial const& material) { return material.name == name; });
        if (known == materials.end()) {
            materials.emplace_back(name, engine::FilePath(), 1);
        }
    }
    std::sort(materials.begin(), materials.end(), MaterialOrder{});
    auto list = find_list_view("material.list");
    if (list.get() == nullptr) {
        return;
    }
    auto const selected = list->selected_index();
    list->clear_items(false);
    for (auto const& material : materials) {
        if (material.path.text.empty()) {
            list->add_text_item(material.name.c_str(), false);
            continue;
        }
        if (!material.user_defined) {
            display.assign("!!! ");
            display.append(material.name.data(), material.name.size());
        } else {
            display = material.name;
        }
        display.append(" -> ");
        base_path.relative_path_via_original(material.path, relative);
        relative.get_text(path_text);
        display.append(path_text.data(), path_text.size());
        list->add_text_item(display.c_str(), false);
    }
    list->layout();
    if (selected != NO_SELECTION && materials.size() > static_cast<std::uint64_t>(static_cast<std::int64_t>(selected))) {
        list->set_selected_index(selected, true);
    }
}

void NL2SCOEditorWindow::select_material() {
    auto list = find_list_view("material.list");
    if (list.get() == nullptr) {
        return;
    }
    auto const selected = list->selected_index();
    if (selected < 0 || materials.size() <= static_cast<std::uint32_t>(selected)) {
        return;
    }
    auto& material = materials[static_cast<std::uint32_t>(selected)];
    if (!material.user_defined) {
        return;
    }
    std::vector<engine::FilePath> chosen;
    if (!material.path.text.empty()) {
        chosen.push_back(material.path);
    }
    MultiBrowserDialog* browser;
    if (base_path.is_file_system_path()) {
        browser = open_material_browser(true, "Scene Object Base", base_path, true);
    } else {
        engine::FilePath const empty;
        browser = open_material_browser(true, nullptr, empty, false);
    }
    if (browser->run(&chosen, false) != engine::gui::DialogResult::accepted) {
        return;
    }
    if (chosen.begin() == chosen.end()) {
        return;
    }
    auto& target = scene_object.files[material.name];
    auto const previous_size = target.text.size();
    target.assign(chosen.front());
    if (previous_size == 0) {
        list->set_selected_index(NO_SELECTION, false);
    }
    mark_modified_if_open();
    rebuild_controls();
}

void NL2SCOEditorWindow::edit_material() {
    auto list = find_list_view("material.list");
    if (list.get() == nullptr) {
        return;
    }
    edit_material_at(list->selected_index());
}

void NL2SCOEditorWindow::edit_material_at(std::int32_t index) {
    auto list = find_list_view("material.list");
    if (index < 0 || list.get() == nullptr) {
        return;
    }
    if (materials.size() <= static_cast<std::uint32_t>(index)) {
        return;
    }
    engine::FilePath chosen;
    auto& material = materials[static_cast<std::uint32_t>(index)];
    auto existing_file = false;
    if (!material.path.text.empty()) {
        if (material.path.is_file_system_path() && material.user_defined) {
            chosen.assign(material.path);
        }
    } else {
        ChosenFiles chosen_files;
        if (!loaded_path.text.empty()) {
            chosen.assign(loaded_path);
            chosen.reduce_to_directory();
            chosen.append_component("New.nl2mat");
        }
        auto const flags = engine::gui::FileDialogFlag::skip_overwrite_confirmation;
        auto const filter = "NoLimits 2 Material file (*.nl2mat)|*.nl2mat||";
        if (choose_files(&flags, "Set NL2MAT File", ".nl2mat", "nolimits::browsematerialfile", &chosen, filter, &chosen_files.files, nullptr) ==
            engine::gui::DialogResult::accepted) {
            chosen.assign(chosen_files.files.front());
            if (engine::File::path_exists(chosen)) {
                existing_file = true;
            } else {
                engine::JobState job;
                auto const program = engine::make_shader_program();
                initialize_material_program(program.get(), &chosen);
                program->save(job, chosen);
                if (!engine::File::path_exists(chosen)) {
                    chosen.clear();
                }
            }
        } else {
            chosen.clear();
        }
    }
    if (chosen.text.empty() || !engine::File::path_exists(chosen)) {
        return;
    }
    auto& target = scene_object.files[material.name];
    if (target.text != chosen.text) {
        target.assign(chosen);
        list->set_selected_index(NO_SELECTION, false);
        mark_modified_if_open();
        rebuild_controls();
    }
    if (!existing_file && editor_instance != nullptr) {
        editor_instance->show_material_window(&chosen);
    }
}
}
