#include "nolimits/terrain_layer_settings_dialog.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_message_dialog.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/label_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/job_state.hpp"
#include "engine/text_format.hpp"
#include "nolimits/editor_scenery_commands.hpp"
#include "nolimits/main.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/terrain_layer_values.hpp"
#include "nolimits/terrain_setup_browsers.hpp"
#include "nolimits/terrain_value_clusters.hpp"
#include "nolimits/texture_browser.hpp"
#include "nolimits/unit_system.hpp"
#include "nolimits/unit_system_calls.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <vector>

namespace nolimits {

namespace {

enum class TerrainBumpMode {
    normal_map,
    height_map,
};

constexpr std::int32_t FOOTSTEP_SOUND_COUNT = 4;
constexpr std::int32_t UNIT_HEIGHT_MINIMUM = -50;
constexpr std::int32_t UNIT_HEIGHT_MAXIMUM = 1000;
constexpr double MAXIMUM_SLOPE_DEGREES = 90.0;
constexpr auto REPEATS_TOLERANCE = 0.001f;
constexpr auto PERCENT_SCALE = 100.0f;
constexpr auto NEGATIVE_ROUNDING_BIAS = -0.49999988f;

}

template <typename Text>
void TerrainLayerSettingsDialog::show_slider_percent(char const* slider_name, char const* label_name, Text format_value) {
    auto slider = find_view(slider_name);
    if (slider.get() == nullptr) {
        return;
    }
    auto const value = slider->numeric_value();
    auto label = find_label_view(label_name);
    if (label.get() == nullptr) {
        return;
    }
    std::string text;
    format_value(text, value);
    label->set_text(text.c_str());
}

TerrainLayerSettingsDialog::TerrainLayerSettingsDialog() {
    engine::FilePath const layout_path("base:data/gui/editor/terrain/terrainlayersettingswindow.xml");
    load_path(layout_path, true);
}

void TerrainLayerSettingsDialog::update_controls() {
    restore_rect("326d616f-578e-495c-b731-05044cac38d8", false);
    engine::gui::Window* const window = this;
    for (auto const* const hidden : {"detailmode.radiogroup", "detailfadestart.textfield", "detailfadestart1.label", "detailfadestart2.label",
                                     "detailfadeend.textfield", "detailfadeend1.label", "detailfadeend2.label", "detailmaskimage.border",
                                     "detailmask.textfield", "browsedetailmask.button", "detailmask.label", "detailmasktexturesize.label",
                                     "detailmasktexturesize.textfield", "detailmasktexturesize.unitlabel"}) {
        window->set_view_visible(hidden, false);
    }
    std::string unit_text(unit_system().get()->length_unit_name());
    for (auto const* const label : {"basetexturesize.unitlabel", "detailtexturesize.unitlabel", "bumptexturesize.unitlabel",
                                    "detailmasktexturesize.unitlabel"}) {
        window->set_view_text_string(label, &unit_text);
    }
    repeats_original = texture_repeats;
    for (std::size_t index = 0; index != texture_repeats.size(); ++index) {
        texture_sizes_shown[index] = unit_system().get()->texture_size_to_unit(texture_repeats[index]);
    }
    texture_sizes_edited = texture_sizes_shown;
    Dialog::update_controls();
    controls_ready = true;
    update_autopaint_controls();
    update_texture_controls(false);
    show_texture_image("texture.textfield", "texture.image");
    show_texture_image("detail.textfield", "detail.image");
    show_texture_image("bump.textfield", "bump.image");
    show_texture_image("specular.textfield", "specular.image");
    show_texture_image("detailmask.textfield", "detailmask.image");
    update_coverage_label();
    update_noise_label();
    update_noise_detail_label();
    update_noise_bias_label();
}

void TerrainLayerSettingsDialog::update_autopaint_controls() {
    engine::gui::Window* const window = this;
    auto autopaint_view = window->find_view("autopaint");
    auto const enabled = autopaint_view.get() != nullptr ? autopaint_view->boolean_value() : false;
    for (auto const* const control : {"autominheight", "autominheightinner", "automaxheightinner", "automaxheight", "autominslope", "autominslopeinner",
                                      "automaxslopeinner", "automaxslope", "coverage.slider", "noise.slider", "noisedetail.slider", "noisebias.slider",
                                      "noisecontrast.textfield"}) {
        window->set_view_enabled(control, enabled);
    }
}

void TerrainLayerSettingsDialog::update_texture_controls(bool changed_by_user) {
    if (!controls_ready) {
        return;
    }
    engine::gui::Window* const window = this;
    auto checked = false;
    auto const bump = window->get_view_boolean("bump.checkbox", &checked) && checked;
    auto const detail = window->get_view_boolean("detail.checkbox", &checked) && checked;
    std::int32_t mode = 0;
    auto const has_mode = window->get_view_integer("bumpmode.radiogroup", &mode);
    auto const height_map_selected = static_cast<TerrainBumpMode>(mode) == TerrainBumpMode::height_map;
    auto const has_detail_mode = window->get_view_integer("detailmode.radiogroup", &mode);
    auto const mask_selected = static_cast<TerrainLayerDetailMode>(mode) == TerrainLayerDetailMode::mask_and_fade;
    window->set_view_enabled("detail.image", detail);
    window->set_view_enabled("browsedetail.button", detail);
    window->set_view_enabled("detail.textfield", detail);
    window->set_view_enabled("bump.textfield", bump);
    window->set_view_enabled("browsebump.button", bump);
    window->set_view_enabled("bump.image", bump);
    window->set_view_enabled("specular.textfield", bump);
    window->set_view_enabled("browsespecular.button", bump);
    window->set_view_enabled("specular.image", bump);
    window->set_view_enabled("bumpmode.radiogroup", bump);
    auto const height_map_enabled = bump && has_mode && height_map_selected;
    window->set_view_enabled("heightmapscale.textfield", height_map_enabled);
    window->set_view_enabled("heightmapscale.label", height_map_enabled);
    window->set_view_enabled("detailtexturesize.textfield", detail);
    auto const mask_enabled = detail && has_detail_mode && mask_selected;
    window->set_view_enabled("detailmasktexturesize.textfield", mask_enabled);
    window->set_view_enabled("bumptexturesize.textfield", bump);
    window->set_view_enabled("detailmode.radiogroup", detail);
    for (auto const* const control : {"detailfadestart.textfield", "detailfadeend.textfield", "detailfadestart1.label", "detailfadestart2.label",
                                      "detailfadeend1.label", "detailfadeend2.label", "detailmask.label", "detailmask.image", "detailmask.textfield",
                                      "browsedetailmask.button"}) {
        window->set_view_enabled(control, mask_enabled);
    }
    if (!changed_by_user) {
        return;
    }
    if (!height_map_enabled) {
        window->set_view_numeric("heightmapscale.textfield", 2.2);
    }
    if (!detail) {
        window->set_view_string("detail.textfield", "");
        show_texture_image("detail.textfield", "detail.image");
    }
    if (!mask_enabled) {
        window->set_view_string("detailmask.textfield", "");
        show_texture_image("detailmask.textfield", "detailmask.image");
    }
    if (!bump) {
        window->set_view_string("bump.textfield", "");
        show_texture_image("bump.textfield", "bump.image");
        window->set_view_string("specular.textfield", "");
        show_texture_image("specular.textfield", "specular.image");
    }
}

void TerrainLayerSettingsDialog::show_texture_image(char const* field, char const* image) {
    engine::FilePath path;
    engine::JobState job;
    {
        auto const base = park_file_path();
        get_view_path(field, base, &path);
    }
    set_view_image(job, image, path, false);
}

void TerrainLayerSettingsDialog::update_coverage_label() {
    show_slider_percent("coverage.slider", "coveragepercent.label", [](std::string& text, double value) {
        auto const scaled = static_cast<float>(value) * PERCENT_SCALE;
        auto const bias = scaled >= 0.0f ? 0.5f : NEGATIVE_ROUNDING_BIAS;
        engine::format_text(text, "%d%%", static_cast<std::int32_t>(scaled + bias));
    });
}

void TerrainLayerSettingsDialog::update_noise_label() {
    show_slider_percent("noise.slider", "noisepercent.label", [](std::string& text, double value) {
        auto const scaled = static_cast<float>(value) * PERCENT_SCALE;
        auto const bias = scaled >= 0.0f ? 0.5f : NEGATIVE_ROUNDING_BIAS;
        engine::format_text(text, "%d%%", static_cast<std::int32_t>(scaled + bias));
    });
}

void TerrainLayerSettingsDialog::update_noise_detail_label() {
    show_slider_percent("noisedetail.slider", "noisedetailpercent.label", [](std::string& text, double value) {
        auto const shifted = static_cast<float>(value) + -1.0f;
        auto const exponent = shifted * 6.0f;
        auto const percent = std::exp(exponent) * PERCENT_SCALE;
        engine::format_text(text, "%.3f%%", static_cast<double>(percent));
    });
}

void TerrainLayerSettingsDialog::update_noise_bias_label() {
    auto bias = 0.0f;
    get_view_float("noisebias.slider", &bias);
    std::string text;
    engine::format_text(text, "%.2f", static_cast<double>(bias));
    set_view_text_string("noisebias.label", &text);
}

void TerrainLayerSettingsDialog::exchange_data(engine::gui::DataExchange* exchange) {
    exchange->string("name.textfield", &name, true);
    exchange->validate_string_length_effect("name.textfield", 1, true);
    exchange->string("description.textfield", &description, true);
    auto const base = park_file_path();
    auto const flags = engine::gui::PathFieldFlag::validated;
    exchange->path("texture.textfield", base, &textures[0], flags);
    exchange->path("detail.textfield", base, &textures[1], flags);
    exchange->path("bump.textfield", base, &textures[2], flags);
    exchange->path("specular.textfield", base, &textures[3], flags);
    exchange->path("detailmask.textfield", base, &detail_mask_texture, flags);
    exchange->integer("detailmode.radiogroup", &detail_mode);
    exchange->converted_float("detailfadestart.textfield", &detail_fade_start, unit_system().get()->distance_converter());
    exchange->converted_float("detailfadeend.textfield", &detail_fade_end, unit_system().get()->distance_converter());
    for (auto const& [field, size] : {std::pair{"detailmasktexturesize.textfield", &texture_sizes_edited[3]},
                                     std::pair{"basetexturesize.textfield", &texture_sizes_edited[0]},
                                     std::pair{"detailtexturesize.textfield", &texture_sizes_edited[1]},
                                     std::pair{"bumptexturesize.textfield", &texture_sizes_edited[2]}}) {
        exchange->double_value(field, size);
        exchange->validate_number_minimum_effect(field, 0.0);
    }
    exchange->check_box("autopaint", &autopaint);
    std::array const height_fields = {"autominheight", "autominheightinner", "automaxheightinner", "automaxheight"};
    for (std::size_t index = 0; index != height_fields.size(); ++index) {
        exchange->float_value(height_fields[index], &height_trapezoid.points[index]);
    }
    for (auto const* const field : height_fields) {
        exchange->validate_number_range_effect(field, unit_system().get()->length_to_unit(UNIT_HEIGHT_MINIMUM),
                                                unit_system().get()->length_to_unit(UNIT_HEIGHT_MAXIMUM));
    }
    TrapezoidRange::validate_effect(exchange, height_fields);
    std::array const slope_fields = {"autominslope", "autominslopeinner", "automaxslopeinner", "automaxslope"};
    for (std::size_t index = 0; index != slope_fields.size(); ++index) {
        exchange->float_value(slope_fields[index], &slope_trapezoid.points[index]);
        exchange->validate_number_range_effect(slope_fields[index], 0.0, MAXIMUM_SLOPE_DEGREES);
    }
    exchange->float_value("noisebias.slider", &noise_bias);
    exchange->float_value("noisecontrast.textfield", &noise_contrast);
    exchange->validate_number_minimum_effect("noisecontrast.textfield", 0.0);
    TrapezoidRange::validate_effect(exchange, slope_fields);
    exchange->float_value("coverage.slider", &coverage);
    exchange->float_value("noise.slider", &noise);
    exchange->float_value("noisedetail.slider", &noise_detail);
    for (auto const* const label : {"autominheightunit.label", "autominheightinnerunit.label", "automaxheightinnerunit.label", "automaxheightunit.label"}) {
        exchange->set_label_text(label, unit_system().get()->length_unit_name());
    }
    exchange->integer("bumpmode.radiogroup", &bump_mode);
    exchange->float_value("heightmapscale.textfield", &height_map_scale);
    exchange->check_box("detail.checkbox", &detail_enabled);
    exchange->check_box("bump.checkbox", &bump_enabled);
    exchange->path_list("footstepsounds.textfield", base, &footstep_sounds);
    auto const footstep_flags = engine::gui::PathListFlag::forbids_empty_items | engine::gui::PathListFlag::exactly_minimum | engine::gui::PathListFlag::exactly_maximum;
    exchange->validate_path_list_effect("footstepsounds.textfield", footstep_flags, 0, FOOTSTEP_SOUND_COUNT);
    exchange->path("autoplantobject.textfield", base, &autoplant_object, flags);
    exchange->set_label_text("detailfadestart2.label", unit_system().get()->length_unit_name());
    exchange->set_label_text("detailfadeend2.label", unit_system().get()->length_unit_name());
}

bool TerrainLayerSettingsDialog::confirm_close(engine::gui::DialogResult reason) {
    remember_rect("326d616f-578e-495c-b731-05044cac38d8");
    auto const accepted = Dialog::confirm_close(reason);
    if (!accepted || texture_sizes_edited == texture_sizes_shown) {
        return accepted;
    }
    for (std::size_t index = 0; index != texture_repeats.size(); ++index) {
        auto const repeats = unit_system().get()->texture_repeats_from_unit(texture_sizes_edited[index]);
        auto const original = repeats_original[index];
        texture_repeats[index] =
            engine::within_relative_tolerance(static_cast<float>(repeats), static_cast<float>(original), REPEATS_TOLERANCE) ? original : repeats;
    }
    return accepted;
}

void TerrainLayerSettingsDialog::help_requested() {
    HelpBrowser::open_page("pages/terrainsettings.html#layersettings");
}

bool TerrainLayerSettingsDialog::handle_pressed(engine::gui::GUIObject* source) {
    if (source->has_identifier("browsetexture.button") || source->has_identifier("texture.image")) {
        browse_texture("texture.textfield", "texture.image");
        return true;
    }
    if (source->has_identifier("browsedetail.button") || source->has_identifier("detail.image")) {
        browse_texture("detail.textfield", "detail.image");
        return true;
    }
    if (source->has_identifier("browsedetailmask.button") || source->has_identifier("detailmask.image")) {
        browse_texture("detailmask.textfield", "detailmask.image");
        return true;
    }
    if (source->has_identifier("browsebump.button") || source->has_identifier("bump.image")) {
        browse_texture("bump.textfield", "bump.image");
        return true;
    }
    if (source->has_identifier("browsespecular.button") || source->has_identifier("specular.image")) {
        browse_texture("specular.textfield", "specular.image");
        return true;
    }
    if (source->has_identifier("browsefootstepsounds.button")) {
        browse_footstep_sounds();
        return true;
    }
    if (source->has_identifier("browseautoplantobject.button")) {
        browse_autoplant_object();
        return true;
    }
    if (source->has_identifier("autopaint")) {
        update_autopaint_controls();
        return true;
    }
    if (source->has_identifier("detail.checkbox") || source->has_identifier("bump.checkbox")) {
        update_texture_controls(true);
        return true;
    }
    return false;
}

bool TerrainLayerSettingsDialog::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::integer_value_changed)) {
        if (!source->has_identifier("bumpmode.radiogroup") && !source->has_identifier("detailmode.radiogroup")) {
            return false;
        }
        update_texture_controls(true);
        return true;
    }
    if (data->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::numeric_value_changed)) {
        return false;
    }
    if (source->has_identifier("coverage.slider")) {
        update_coverage_label();
        return true;
    }
    if (source->has_identifier("noise.slider")) {
        update_noise_label();
        return true;
    }
    if (source->has_identifier("noisedetail.slider")) {
        update_noise_detail_label();
        return true;
    }
    if (source->has_identifier("noisebias.slider")) {
        update_noise_bias_label();
        return true;
    }
    return false;
}

bool TerrainLayerSettingsDialog::handle_action(engine::gui::View* view) {
    auto* const object = view;
    if (object->has_identifier("texture.textfield")) {
        show_texture_image("texture.textfield", "texture.image");
    } else if (object->has_identifier("detail.textfield")) {
        show_texture_image("detail.textfield", "detail.image");
    } else if (object->has_identifier("detailmask.textfield")) {
        show_texture_image("detailmask.textfield", "detailmask.image");
    } else if (object->has_identifier("bump.textfield")) {
        show_texture_image("bump.textfield", "bump.image");
    } else if (object->has_identifier("specular.textfield")) {
        show_texture_image("specular.textfield", "specular.image");
    }
    return false;
}

void TerrainLayerSettingsDialog::browse_texture(char const* field, char const* image) {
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
        show_texture_image(field, image);
    }
}

void TerrainLayerSettingsDialog::browse_footstep_sounds() {
    std::vector<engine::FilePath> selected;
    auto* const browser = open_footstep_sound_browser();
    {
        auto const base = park_file_path();
        get_view_path_list("footstepsounds.textfield", base, &selected);
    }
    if (browser->run(&selected, true) != engine::gui::DialogResult::accepted) {
        return;
    }
    if (selected.size() != static_cast<std::size_t>(FOOTSTEP_SOUND_COUNT)) {
        auto const buttons = engine::gui::MessageDialogFlag::ok | engine::gui::MessageDialogFlag::info_icon;
        engine::gui::MessageDialog::show_modal("Select footstep sounds", "Exactly 4 files need to be selected", &buttons);
        return;
    }
    auto const base = park_file_path();
    set_view_path_list("footstepsounds.textfield", base, selected, false, true);
}

void TerrainLayerSettingsDialog::browse_autoplant_object() {
    std::vector<engine::FilePath> selected;
    MultiBrowserDialog* browser;
    {
        auto const base = park_file_path();
        browser = open_scene_object_browser("Park Base", base, true, false);
    }
    engine::FilePath resolved;
    engine::FilePath path;
    std::string text;
    get_view_string("autoplantobject.textfield", &text);
    path.set_text(text.c_str());
    {
        auto const base = park_file_path();
        base.resolve_relative(path, resolved);
    }
    selected.push_back(resolved);
    if (browser->run(&selected, false) == engine::gui::DialogResult::accepted && !selected.empty()) {
        show_autoplant_object(selected.front());
    }
}

void TerrainLayerSettingsDialog::show_autoplant_object(engine::FilePath const& object) {
    engine::FilePath relative;
    std::string text;
    bool made_relative;
    {
        auto const base = park_file_path();
        made_relative = object.make_relative(base, relative, false);
    }
    (made_relative ? relative : object).get_text(text);
    set_view_string("autoplantobject.textfield", text.c_str());
}

}
