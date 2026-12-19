#include "nolimits/terrain_settings_dialog.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_message_dialog.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/list_item.hpp"
#include "engine/gui/list_view.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "engine/text_format.hpp"
#include "nolimits/main.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/terrain_layer_settings_dialog.hpp"
#include "nolimits/terrain_layers_save_dialog.hpp"
#include "nolimits/terrain_layers_setup.hpp"
#include "nolimits/terrain_settings.hpp"
#include "nolimits/terrain_setup_browsers.hpp"
#include "nolimits/terrain_water_setup.hpp"
#include "nolimits/texture_browser.hpp"
#include "nolimits/unit_system.hpp"
#include "nolimits/unit_system_calls.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
constexpr std::int32_t MAXIMUM_LAYER_COUNT = 8;
constexpr std::int32_t NO_SELECTION = -1;
constexpr std::int32_t job_message_level = 10;
constexpr std::int32_t FOOTSTEP_SOUND_COUNT = 4;
}

TerrainSettingsDialog::TerrainSettingsDialog() {
    water.assign_defaults();
    engine::FilePath const layout_path("base:data/gui/editor/terrain/terrainsettingswindow.xml");
    load_path(layout_path, true);
}

void TerrainSettingsDialog::update_controls() {
    restore_rect("71f75109-5539-4a6a-838e-15f43c5e3817", false);
    water_repeats_original = {water.diffuse_repeats, water.bump_repeats};
    for (std::size_t index = 0; index != water_repeats_original.size(); ++index) {
        water_texture_sizes_shown[index] = unit_system().get()->texture_size_to_unit(water_repeats_original[index]);
    }
    water_texture_sizes_edited = water_texture_sizes_shown;
    Dialog::update_controls();
    std::string unit_text(unit_system().get()->length_unit_name());
    set_view_text_string("watertexturesizeunit.label", &unit_text);
    set_view_text_string("waterbumptexturesizeunit.label", &unit_text);
    refresh_layer_list(true);
    show_water_image("watertexture.textfield", "watertexture.image");
    show_water_image("waterbumptexture.textfield", "waterbump.image");
}

std::int32_t TerrainSettingsDialog::selected_layer_index() {
    auto list = find_list_view("layerlist");
    if (list.get() == nullptr) {
        return NO_SELECTION;
    }
    auto const item_count = static_cast<std::int32_t>(list->items.size());
    for (std::int32_t index = 0; index < item_count; ++index) {
        if (list->item(index)->selected != 0) {
            return index;
        }
    }
    return NO_SELECTION;
}

void TerrainSettingsDialog::refresh_layer_list(bool rebuild) {
    auto const count = layer_count;
    auto const listed = selected_layer_index();
    auto const selected = count > listed ? listed : NO_SELECTION;
    if (rebuild) {
        auto list = find_list_view("layerlist");
        if (list.get() != nullptr) {
            list->clear_items(false);
            for (std::int32_t index = 0; index < count; ++index) {
                auto& layer = layers[static_cast<std::size_t>(index)];
                auto text = std::to_string(index + 1);
                text.append(": ");
                text.append(layer.name);
                if (layer.autopaint_enabled) {
                    text.append(" [Autopaint]");
                }
                auto item = engine::gui::ListItem::create_with_text(&text);
                if (selected == index) {
                    item->selected = 1;
                }
                list->add_item(std::move(item), false);
            }
            list->layout();
        }
    }
    auto const layer_selected = count > 0 && selected != NO_SELECTION;
    auto const removable = count > 1 && selected != NO_SELECTION;
    set_view_enabled("removelayer.button", removable);
    set_view_enabled("addlayer.button", count < MAXIMUM_LAYER_COUNT);
    set_view_enabled("layersettings.button", layer_selected);
    set_view_enabled("layerup.button", removable && selected != 0);
    set_view_enabled("layerdown.button", removable && selected + 1 < count);
    set_view_enabled("loadlayer.button", layer_selected);
    set_view_enabled("savelayer.button", layer_selected);
    set_view_string("layerdescription.textfield", layer_selected ? layers[static_cast<std::size_t>(selected)].description.c_str() : "");
}

void TerrainSettingsDialog::show_water_image(char const* field, char const* image) {
    auto field_view = find_text_field_view(field);
    engine::FilePath path;
    engine::JobState job;
    if (field_view.get() != nullptr) {
        path.set_text(field_view->string_value().c_str());
        auto const base = park_file_path();
        base.resolve_relative(path, path);
    }
    set_view_image(job, image, path, false);
}

bool TerrainSettingsDialog::handle_pressed(engine::gui::GUIObject* source) {
    engine::JobState job;
    if (source->has_identifier("addlayer.button")) {
        auto const index = layer_count;
        if (index <= MAXIMUM_LAYER_COUNT - 1) {
            auto& added = layers[static_cast<std::size_t>(index)];
            added.reset_to_defaults();
            added.assign_unique_id();
            layer_count = index + 1;
            refresh_layer_list(true);
        }
        return true;
    }
    if (source->has_identifier("removelayer.button")) {
        remove_layer();
        return true;
    }
    if (source->has_identifier("layersettings.button")) {
        edit_layer();
        return true;
    }
    if (source->has_identifier("layerup.button")) {
        move_layer(-1);
        return true;
    }
    if (source->has_identifier("layerdown.button")) {
        move_layer(1);
        return true;
    }
    if (source->has_identifier("watertexturebrowse.button") || source->has_identifier("watertexture.image")) {
        browse_water_texture("watertexture.textfield", "watertexture.image");
        return true;
    }
    if (source->has_identifier("waterbumpbrowse.button") || source->has_identifier("waterbump.image")) {
        browse_water_texture("waterbumptexture.textfield", "waterbump.image");
        return true;
    }
    if (source->has_identifier("loadlayerssetup.button")) {
        load_layers_setup();
        return true;
    }
    if (source->has_identifier("savelayerssetup.button")) {
        save_layers_setup();
        return true;
    }
    if (source->has_identifier("loadlayer.button")) {
        load_layer();
        return true;
    }
    if (source->has_identifier("savelayer.button")) {
        save_layer();
        return true;
    }
    if (source->has_identifier("loadwatersetup.button")) {
        load_water_setup();
        return true;
    }
    if (source->has_identifier("savewatersetup.button")) {
        save_water_setup();
        return true;
    }
    return false;
}

void TerrainSettingsDialog::remove_layer() {
    auto const selected = selected_layer_index();
    if (selected == NO_SELECTION) {
        if (layer_count == 0) {
            return;
        }
        --layer_count;
        refresh_layer_list(true);
        return;
    }
    if (selected < MAXIMUM_LAYER_COUNT - 1) {
        for (auto index = static_cast<std::size_t>(selected); index != static_cast<std::size_t>(MAXIMUM_LAYER_COUNT - 1); ++index) {
            layers[index].assign(layers[index + 1]);
        }
    }
    --layer_count;
    if (selected >= 1) {
        auto list = find_list_view("layerlist");
        if (list.get() != nullptr) {
            list->set_selected_index(selected - 1, true);
        }
    }
    refresh_layer_list(true);
}

void TerrainSettingsDialog::edit_layer() {
    auto list = find_list_view("layerlist");
    if (list.get() == nullptr) {
        return;
    }
    auto const item_count = static_cast<std::int32_t>(list->items.size());
    auto const current_layer_count = layer_count;
    std::int32_t selected = 0;
    for (; selected < item_count; ++selected) {
        if (list->item(selected)->selected != 0) {
            break;
        }
    }
    if (selected >= item_count || selected >= current_layer_count) {
        return;
    }
    engine::IntrusivePointer<TerrainLayerSettingsDialog> const editor(new TerrainLayerSettingsDialog());
    auto& layer = layers[static_cast<std::size_t>(selected)];
    editor->name = layer.name;
    editor->description = layer.description;
    editor->textures[0].assign(layer.textures[0]);
    editor->textures[1].assign(layer.textures[1]);
    editor->textures[2].assign(layer.textures[2]);
    editor->textures[3].assign(layer.textures[3]);
    editor->autoplant_object.assign(layer.autoplant_object);
    editor->texture_repeats[0] = layer.texture_repeats[0];
    editor->texture_repeats[1] = layer.texture_repeats[1];
    editor->texture_repeats[2] = layer.texture_repeats[2];
    editor->height_map_scale = layer.height_map_scale;
    editor->autopaint = layer.autopaint_enabled;
    for (std::size_t index = 0; index != layer.height_trapezoid.points.size(); ++index) {
        editor->height_trapezoid.points[index] =
            static_cast<float>(unit_system().get()->length_to_unit(static_cast<double>(layer.height_trapezoid.points[index])));
    }
    editor->slope_trapezoid = layer.slope_trapezoid;
    editor->coverage = layer.strength_and_noise_strength[0];
    editor->noise = layer.strength_and_noise_strength[1];
    auto noise_detail = 0.0f;
    if (!(layer.noise_scale <= 0.0f)) {
        noise_detail = std::log(layer.noise_scale) / 6.0f + 1.0f;
    }
    editor->noise_detail = noise_detail;
    editor->noise_contrast = layer.noise_contrast;
    editor->noise_bias = layer.noise_bias;
    editor->detail_enabled = !layer.textures[1].text.empty();
    editor->bump_enabled = !layer.textures[2].text.empty();
    editor->bump_mode = static_cast<std::int32_t>(layer.height_map_enabled);
    editor->texture_repeats[3] = layer.detail_mask_repeats;
    editor->detail_mask_texture.assign(layer.detail_mask_texture);
    editor->detail_mode = static_cast<std::int32_t>(layer.detail_mode);
    editor->detail_fade_start = layer.detail_fade_start;
    editor->detail_fade_end = layer.detail_fade_end;
    editor->footstep_sounds.resize(FOOTSTEP_SOUND_COUNT);
    editor->footstep_sounds[0].assign(layer.listed_paths[0]);
    editor->footstep_sounds[1].assign(layer.listed_paths[1]);
    editor->footstep_sounds[2].assign(layer.listed_paths[2]);
    editor->footstep_sounds[3].assign(layer.listed_paths[3]);
    if (editor->run_modal() != engine::gui::DialogResult::accepted) {
        return;
    }
    layer.name = editor->name;
    layer.description = editor->description;
    layer.textures[0].assign(editor->textures[0]);
    layer.textures[1].assign(editor->textures[1]);
    layer.textures[2].assign(editor->textures[2]);
    layer.textures[3].assign(editor->textures[3]);
    layer.autoplant_object.assign(editor->autoplant_object);
    layer.texture_repeats[0] = static_cast<float>(editor->texture_repeats[0]);
    layer.texture_repeats[1] = static_cast<float>(editor->texture_repeats[1]);
    layer.texture_repeats[2] = static_cast<float>(editor->texture_repeats[2]);
    layer.autopaint_enabled = editor->autopaint;
    for (std::size_t index = 0; index != layer.height_trapezoid.points.size(); ++index) {
        layer.height_trapezoid.points[index] =
            static_cast<float>(unit_system().get()->length_from_unit(static_cast<double>(editor->height_trapezoid.points[index])));
    }
    layer.slope_trapezoid = editor->slope_trapezoid;
    layer.strength_and_noise_strength[0] = editor->coverage;
    layer.strength_and_noise_strength[1] = editor->noise;
    layer.noise_scale = std::exp((editor->noise_detail + -1.0f) * 6.0f);
    layer.noise_contrast = std::fmax(editor->noise_contrast, 0.0f);
    layer.noise_bias = engine::unit_clamped(editor->noise_bias);
    layer.height_map_enabled = editor->bump_mode != 0;
    layer.height_map_scale = editor->height_map_scale;
    layer.detail_mask_texture.assign(editor->detail_mask_texture);
    layer.detail_mask_repeats = static_cast<float>(editor->texture_repeats[3]);
    layer.detail_mode = static_cast<TerrainLayerDetailMode>(editor->detail_mode);
    layer.detail_fade_start = std::max(editor->detail_fade_start, 0.0f);
    layer.detail_fade_end = std::max(editor->detail_fade_end, 0.0f);
    if (layer.detail_fade_start > layer.detail_fade_end) {
        std::swap(layer.detail_fade_start, layer.detail_fade_end);
    }
    auto const sound_count = editor->footstep_sounds.size();
    if (sound_count != 0 && sound_count != static_cast<std::size_t>(FOOTSTEP_SOUND_COUNT)) {
        auto const buttons = engine::gui::MessageDialogFlag::ok | engine::gui::MessageDialogFlag::error_icon;
        engine::gui::MessageDialog::show_modal("Dialog input error", "Either none or exactly 4 footstep sound files need to be specified", &buttons);
    } else {
        for (std::size_t index = 0; index != layer.listed_paths.size(); ++index) {
            if (editor->footstep_sounds.empty()) {
                layer.listed_paths[index].clear();
            } else {
                layer.listed_paths[index].assign(editor->footstep_sounds[index]);
            }
        }
    }
    refresh_layer_list(true);
}

void TerrainSettingsDialog::move_layer(std::int32_t direction) {
    auto const selected = selected_layer_index();
    if (selected == NO_SELECTION || direction == 0) {
        return;
    }
    auto const target = selected + direction;
    if (target < 0 || target >= layer_count) {
        return;
    }
    std::swap(layers[static_cast<std::size_t>(target)], layers[static_cast<std::size_t>(selected)]);
    auto list = find_list_view("layerlist");
    if (list.get() != nullptr) {
        list->set_selected_index(target, true);
    }
    refresh_layer_list(true);
}

void TerrainSettingsDialog::browse_water_texture(char const* field, char const* image) {
    std::vector<engine::FilePath> selected;
    MultiBrowserDialog* browser;
    {
        auto const base = park_file_path();
        browser = open_texture_browser("Park Base", &base, false, false, false, false);
    }
    engine::FilePath path;
    {
        auto const base = park_file_path();
        get_view_path(field, base, &path);
    }
    if (!path.text.empty()) {
        selected.push_back(path);
    }
    if (browser->run(&selected, false) == engine::gui::DialogResult::accepted && !selected.empty()) {
        {
            auto const base = park_file_path();
            set_view_path(field, base, selected.front(), false, true);
        }
        show_water_image(field, image);
    }
}

bool TerrainSettingsDialog::handle_action(engine::gui::View* view) {
    auto* const object = view;
    if (object->has_identifier("watertexture.textfield")) {
        show_water_image("watertexture.textfield", "watertexture.image");
    } else if (object->has_identifier("waterbumptexture.textfield")) {
        show_water_image("waterbumptexture.textfield", "waterbump.image");
    }
    return false;
}

bool TerrainSettingsDialog::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::item_double_clicked)) {
        if (!source->has_identifier("layerlist")) {
            return false;
        }
        edit_layer();
        return true;
    }
    if (data->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::selection_changed)) {
        return false;
    }
    if (!source->has_identifier("layerlist")) {
        return false;
    }
    refresh_layer_list(false);
    return true;
}

void TerrainSettingsDialog::help_requested() {
    HelpBrowser::open_page("pages/terrainsettings.html");
}

void TerrainSettingsDialog::exchange_data(engine::gui::DataExchange* exchange) {
    exchange->float_value("waterdensity.textfield", &water.density);
    exchange->validate_number_range_effect("waterdensity.textfield", 0.0, 100.0);
    {
        auto const base = park_file_path();
        auto const flags = engine::gui::PathFieldFlag::validated;
        exchange->path("watertexture.textfield", base, &water.diffuse_texture, flags);
    }
    {
        auto const base = park_file_path();
        auto const flags = engine::gui::PathFieldFlag::validated;
        exchange->path("waterbumptexture.textfield", base, &water.bump_texture, flags);
    }
    exchange->float_value("waterreflection.slider", &water.reflection);
    exchange->float_value("waterwaves.slider", &water.wave_strength);
    exchange->double_value("watertexturesize.textfield", &water_texture_sizes_edited[0]);
    exchange->validate_number_minimum_effect("watertexturesize.textfield", 0.0);
    exchange->boolean("waterbumpmode.radiogroup", &water.enabled);
    exchange->float_value("waterheightmapscale.textfield", &water.height_map_scale);
    exchange->double_value("waterbumptexturesize.textfield", &water_texture_sizes_edited[1]);
    exchange->validate_number_minimum_effect("waterbumptexturesize.textfield", 0.0);
}

bool TerrainSettingsDialog::confirm_close(engine::gui::DialogResult reason) {
    remember_rect("71f75109-5539-4a6a-838e-15f43c5e3817");
    auto const accepted = Dialog::confirm_close(reason);
    if (!accepted || water_texture_sizes_edited == water_texture_sizes_shown) {
        return accepted;
    }
    std::array<double, 2> repeats{};
    for (std::size_t index = 0; index != repeats.size(); ++index) {
        auto const converted = unit_system().get()->texture_repeats_from_unit(water_texture_sizes_edited[index]);
        auto const original = water_repeats_original[index];
        repeats[index] =
            engine::within_relative_tolerance(static_cast<float>(converted), static_cast<float>(original), 0.001f) ? original : converted;
    }
    water.diffuse_repeats = static_cast<float>(repeats[0]);
    water.bump_repeats = static_cast<float>(repeats[1]);
    return accepted;
}

void TerrainSettingsDialog::load_layers_setup() {
    std::vector<engine::FilePath> selected;
    if (open_layers_setup_browser()->run(&selected, false) != engine::gui::DialogResult::accepted) {
        return;
    }
    engine::JobState job;
    TerrainLayersSetupScope scope;
    if (scope.setup.load(job, *selected.data())) {
        layer_count = scope.setup.layer_count < MAXIMUM_LAYER_COUNT ? scope.setup.layer_count : MAXIMUM_LAYER_COUNT;
        for (std::int32_t index = 0; index < layer_count; ++index) {
            layers[static_cast<std::size_t>(index)].assign(scope.setup.layers[static_cast<std::size_t>(index)]);
            layers[static_cast<std::size_t>(index)].assign_unique_id();
        }
    }
    transfer_data(false, nullptr);
    refresh_layer_list(true);
    engine::show_job_messages(&job, job_message_level);
}

void TerrainSettingsDialog::save_layers_setup() {
    if (!transfer_data(true, nullptr)) {
        return;
    }
    engine::JobState job;
    engine::IntrusivePointer<TerrainLayersSaveDialog> const save_dialog(new TerrainLayersSaveDialog(false));
    if (save_dialog->run_modal() == engine::gui::DialogResult::accepted) {
        engine::FilePath save_path;
        bool accepted;
        {
            engine::FilePath default_name("setup.nl2TerrainLayers");
            accepted = choose_file("Save Terrain Layers Setup File", ".nl2TerrainLayers", "nolimits::savelayersetup", &default_name,
                                   terrain_layers_file_filter(), &save_path, nullptr);
        }
        if (accepted) {
            TerrainLayersSetupScope scope;
            scope.setup.description = save_dialog->description;
            if (save_dialog->preview != nullptr) {
                scope.setup.preview = save_dialog->preview;
            }
            scope.setup.layer_count = layer_count;
            for (std::int32_t index = 0; index < layer_count; ++index) {
                scope.setup.layers[static_cast<std::size_t>(index)].assign(layers[static_cast<std::size_t>(index)]);
            }
            if (scope.setup.save(job, save_path)) {
                open_layers_setup_browser()->add_recent_path(save_path);
            }
        }
    }
    engine::show_job_messages(&job, job_message_level);
}

void TerrainSettingsDialog::load_layer() {
    auto const current_layer_count = layer_count;
    auto const index = selected_layer_index();
    if (current_layer_count < 1 || index < 0 || index >= current_layer_count) {
        return;
    }
    std::vector<engine::FilePath> selected;
    if (open_layer_browser()->run(&selected, false) != engine::gui::DialogResult::accepted) {
        return;
    }
    engine::JobState job;
    TerrainLayersSetupScope scope;
    if (scope.setup.load(job, *selected.data()) && scope.setup.layer_count > 0) {
        auto& layer = layers[static_cast<std::size_t>(index)];
        auto const id = layer.id;
        layer.assign(scope.setup.layers[0]);
        layer.id = id;
    }
    transfer_data(false, nullptr);
    refresh_layer_list(true);
    engine::show_job_messages(&job, job_message_level);
}

void TerrainSettingsDialog::save_layer() {
    if (!transfer_data(true, nullptr)) {
        return;
    }
    auto const current_layer_count = layer_count;
    auto const index = selected_layer_index();
    if (current_layer_count < 1 || index < 0 || index >= current_layer_count) {
        return;
    }
    engine::JobState job;
    engine::FilePath save_path;
    engine::IntrusivePointer<TerrainLayersSaveDialog> const save_dialog(new TerrainLayersSaveDialog(false));
    if (save_dialog->run_modal() == engine::gui::DialogResult::accepted) {
        auto& layer = layers[static_cast<std::size_t>(index)];
        std::string file_name{layer.name};
        if (file_name.empty()) {
            file_name.assign("layer");
        }
        file_name.append(".nl2TerrainLayer");
        bool accepted;
        {
            engine::FilePath default_name(file_name.c_str());
            accepted = choose_file("Save Terrain Layer File", ".nl2TerrainLayer", "nolimits::savelayersetup", &default_name, terrain_layer_file_filter(), &save_path,
                                   nullptr);
        }
        if (accepted) {
            TerrainLayersSetupScope scope;
            scope.setup.description = save_dialog->description;
            if (save_dialog->preview != nullptr) {
                scope.setup.preview = save_dialog->preview;
            }
            scope.setup.layer_count = 1;
            scope.setup.layers[0].assign(layer);
            if (scope.setup.save(job, save_path)) {
                open_layer_browser()->add_recent_path(save_path);
            }
        }
    }
    engine::show_job_messages(&job, job_message_level);
}

void TerrainSettingsDialog::load_water_setup() {
    std::vector<engine::FilePath> selected;
    if (open_water_setup_browser()->run(&selected, false) != engine::gui::DialogResult::accepted) {
        return;
    }
    engine::FilePath directory;
    selected.data()->get_directory(directory);
    engine::JobState job;
    TerrainWaterSetupScope scope;
    if (scope.setup.load(job, *selected.data())) {
        water_texture_sizes_edited[0] = unit_system().get()->texture_size_to_unit(scope.setup.water.diffuse_repeats);
        water_texture_sizes_edited[1] = unit_system().get()->texture_size_to_unit(scope.setup.water.bump_repeats);
        assign_water_texture_settings(water, scope.setup.water);
    }
    transfer_data(false, nullptr);
    engine::show_job_messages(&job, job_message_level);
}

void TerrainSettingsDialog::save_water_setup() {
    if (!transfer_data(true, nullptr)) {
        return;
    }
    engine::JobState job;
    engine::FilePath save_path;
    engine::IntrusivePointer<TerrainLayersSaveDialog> const save_dialog(new TerrainLayersSaveDialog(true));
    if (save_dialog->run_modal() != engine::gui::DialogResult::accepted) {
        return;
    }
    bool accepted;
    {
        engine::FilePath default_name("setup.nl2TerrainWater");
        accepted = choose_file("Save Terrain Water Setup File", ".nl2TerrainWater", "nolimits::savewatersetup", &default_name, terrain_water_file_filter(),
                               &save_path, nullptr);
    }
    if (!accepted) {
        return;
    }
    TerrainWaterSetupScope scope;
    scope.setup.description = save_dialog->description;
    if (save_dialog->preview != nullptr) {
        scope.setup.preview = save_dialog->preview;
    }
    assign_water_texture_settings(scope.setup.water, water);
    scope.setup.water.diffuse_repeats = static_cast<float>(unit_system().get()->texture_repeats_from_unit(water_texture_sizes_edited[0]));
    scope.setup.water.bump_repeats = static_cast<float>(unit_system().get()->texture_repeats_from_unit(water_texture_sizes_edited[1]));
    if (scope.setup.save(job, save_path)) {
        open_water_setup_browser()->add_recent_path(save_path);
    }
}
}
