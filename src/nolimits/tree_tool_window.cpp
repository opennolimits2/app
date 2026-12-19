#include "nolimits/tree_tool_window.hpp"

#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "engine/xml.hpp"
#include "nolimits/chosen_files.hpp"
#include "nolimits/editor_import_coaster.hpp"
#include "nolimits/main.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/setup_dialog.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {

namespace {

constexpr std::uint32_t LOD_COUNT = 3;
constexpr auto lod0_path_flags = engine::gui::PathFieldFlag::validated | engine::gui::PathFieldFlag::forbids_blank | engine::gui::PathFieldFlag::forbids_protocol | engine::gui::PathFieldFlag::base_may_be_empty;
constexpr auto lod_path_flags = engine::gui::PathFieldFlag::validated | engine::gui::PathFieldFlag::base_may_be_empty;

constexpr auto LOD_BUTTON_NAMES = std::array{"lod0.button", "lod1.button", "lod2.button"};

constexpr auto SETUP_TITLE_LOAD = "Load Setup";
constexpr auto SETUP_TITLE_SAVE = "Save Setup";
constexpr auto SETUP_EXTENSION = ".nl2treetool";
constexpr auto SETUP_IDENTIFIER = "41352ce6-7aef-11f1-8cca-bcfce7189687";
constexpr auto SETUP_FILTER = "NoLimits 2 Tree-Tool Setup file (*.nl2treetool)|*.nl2treetool||";
constexpr auto SETUP_FILE_NAME = "setup.nl2treetool";

constexpr auto RESOLUTION_NAMES = std::array{"8x64x64", "8x64x128", "8x128x128", "8x128x256", "8x256x256", "8x256x512"};
constexpr auto LIGHTING_NAMES = std::array{"auto", "simple", "basic", "bump"};
constexpr auto STEM_COLOR_NAMES = std::array{"none", "factor08", "factor06", "factor05", "factor04"};
constexpr auto LEAF_COLOR_NAMES = std::array{"none",    "fromdbo", "autumn1",       "autumn2",       "autumn3",      "darker1",
                                             "darker2", "darker3", "desaturation1", "desaturation2", "desaturation3"};

constexpr std::int32_t MINIMUM_SUPER_SAMPLING = 1;
constexpr std::int32_t MAXIMUM_SUPER_SAMPLING = 8;
constexpr std::int32_t MAXIMUM_OCCLUSION_RAYS = 1000;

struct ConversionScope {
    TreeTool value;

    explicit ConversionScope(std::string const& title_text) : value(title_text) {
    }
};

std::int32_t choice_index(std::vector<TreeToolChoice> const& choices, std::vector<TreeToolChoiceMapping> const& mappings, std::int32_t key) {
    auto value = key;
    for (auto const& mapping : mappings) {
        if (mapping.key == key) {
            value = mapping.value;
            break;
        }
    }
    std::int32_t index = 0;
    for (auto const& choice : choices) {
        if (choice.value == value) {
            return index;
        }
        ++index;
    }
    index = 0;
    for (auto const& choice : choices) {
        if (choice.is_default) {
            return index;
        }
        ++index;
    }
    return -1;
}

std::int32_t choice_value(std::vector<TreeToolChoice> const& choices, std::int32_t index) {
    if (index >= 0 && static_cast<std::uint64_t>(static_cast<std::uint32_t>(index)) < choices.size()) {
        return choices[index].value;
    }
    for (auto const& choice : choices) {
        if (choice.is_default) {
            return choice.value;
        }
    }
    return 0;
}

template <std::size_t Count>
std::int32_t name_index(std::array<char const*, Count> const& names, std::string const& text) {
    for (std::size_t index = 0; index != Count; ++index) {
        if (text == names[index]) {
            return static_cast<std::int32_t>(index);
        }
    }
    return -1;
}

std::string lod_tag_name(std::int32_t index) {
    auto name = std::to_string(index);
    name.insert(0, "lod");
    return name;
}

}

void TreeToolWindowIntern::add_choice(std::vector<TreeToolChoice>& choices, char const* name, std::int32_t value, bool is_default) {
    auto& entry = choices.emplace_back();
    entry.name.assign(name);
    entry.value = value;
    entry.is_default = is_default;
}

void TreeToolWindowIntern::fill_combo_box(engine::gui::ComboBoxView* combo_box, std::vector<TreeToolChoice> const& choices) {
    combo_box->clear_items(false);
    for (auto const& choice : choices) {
        combo_box->add_item(choice.name.c_str(), false);
    }
    combo_box->refresh_items();
}

std::int32_t TreeToolWindowIntern::exchange_choice(engine::gui::DataExchange* exchange, char const* name, std::vector<TreeToolChoice> const& choices,
                                                   std::vector<TreeToolChoiceMapping> const& mappings, std::int32_t key) {
    auto index = choice_index(choices, mappings, key);
    exchange->integer(name, &index);
    return choice_value(choices, index);
}

TreeToolWindowIntern::TreeToolWindowIntern() {
    add_choice(leaf_color_sets, "None", 0, true);
    add_choice(leaf_color_sets, "From DBO", 1, false);
    add_choice(leaf_color_sets, "Autumn 1", 2, false);
    add_choice(leaf_color_sets, "Autumn 2", 3, false);
    add_choice(leaf_color_sets, "Autumn 3", 4, false);
    add_choice(leaf_color_sets, "Darker 1", 5, false);
    add_choice(leaf_color_sets, "Darker 2", 6, false);
    add_choice(leaf_color_sets, "Darker 3", 7, false);
    add_choice(leaf_color_sets, "Desaturation 1", 8, false);
    add_choice(leaf_color_sets, "Desaturation 2", 9, false);
    add_choice(leaf_color_sets, "Desaturation 3", 10, false);
    add_choice(stem_color_sets, "None", 0, true);
    add_choice(stem_color_sets, "Darker (80% brightness)", 1, false);
    add_choice(stem_color_sets, "Darker (60% brightness)", 2, false);
    add_choice(stem_color_sets, "Darker (50% brightness)", 3, false);
    add_choice(stem_color_sets, "Darker (40% brightness)", 4, false);
    add_choice(sprite_resolutions, "64 x 64 (x 8)", 0, false);
    add_choice(sprite_resolutions, "64 x 128 (x 8)", 1, false);
    add_choice(sprite_resolutions, "128 x 128 (x 8)", 2, false);
    add_choice(sprite_resolutions, "128 x 256 (x 8)", 3, false);
    add_choice(sprite_resolutions, "256 x 256 (x 8)", 4, true);
    add_choice(sprite_resolutions, "256 x 512 (x 8)", 5, true);
    add_choice(lighting_modes, "Auto", static_cast<std::int32_t>(TreeToolLightingMode::automatic), true);
    add_choice(lighting_modes, "Simple", static_cast<std::int32_t>(TreeToolLightingMode::simple), false);
    add_choice(lighting_modes, "Basic", static_cast<std::int32_t>(TreeToolLightingMode::basic), false);
    add_choice(lighting_modes, "With Normal Map", static_cast<std::int32_t>(TreeToolLightingMode::bump), false);
    settings.occlusion_scale = 1.7f;
    settings.occlusion_threshold = 0.65f;
    settings.occlusion_ray_count = 50;
    engine::FilePath const layout_path("base:data/gui/editor/develop/treeittoolwindow.xml");
    load_path(layout_path, false);
}

TreeToolWindowIntern::~TreeToolWindowIntern() = default;

void TreeToolWindowIntern::update_controls() {
    auto* const window = this;
    window->set_title_text("Tree It to NL2 Conversion Tool v.0.6.4");
    auto combo_box = window->find_combo_box_view("lightingmode.combobox");
    if (combo_box.get() != nullptr) {
        fill_combo_box(combo_box.get(), lighting_modes);
    }
    combo_box = window->find_combo_box_view("colorsetleafs.combobox");
    if (combo_box.get() != nullptr) {
        fill_combo_box(combo_box.get(), leaf_color_sets);
    }
    combo_box = window->find_combo_box_view("colorsetstems.combobox");
    if (combo_box.get() != nullptr) {
        fill_combo_box(combo_box.get(), stem_color_sets);
    }
    combo_box = window->find_combo_box_view("spriteresolution.combobox");
    if (combo_box.get() != nullptr) {
        fill_combo_box(combo_box.get(), sprite_resolutions);
    }
    auto text_field = window->find_text_field_view("supersampling.textfield");
    if (text_field.get() != nullptr) {
        text_field->set_value_type(engine::gui::TextFieldValueType::integer);
        text_field->set_integer_range(MINIMUM_SUPER_SAMPLING, MAXIMUM_SUPER_SAMPLING);
    }
    text_field = window->find_text_field_view("numocclusionrays.textfield");
    if (text_field.get() != nullptr) {
        text_field->set_value_type(engine::gui::TextFieldValueType::integer);
        text_field->set_integer_range(0, MAXIMUM_OCCLUSION_RAYS);
    }
    text_field = window->find_text_field_view("occlusionthreshold.textfield");
    if (text_field.get() != nullptr) {
        text_field->set_value_type(engine::gui::TextFieldValueType::number);
        text_field->set_number_range(0.0, 1.0);
    }
    Dialog::update_controls();
    refresh_controls();
}

void TreeToolWindowIntern::refresh_controls() {
    auto* const window = this;
    auto const is_nl2sco = settings.mode == TreeToolMode::nl2sco;
    if (is_nl2sco) {
        window->set_view_string("lod1.textfield", "");
        window->set_view_string("lod2.textfield", "");
    }
    window->set_view_enabled("lod1.textfield", !is_nl2sco);
    window->set_view_enabled("lod1.button", !is_nl2sco);
    window->set_view_enabled("lod2.textfield", !is_nl2sco);
    window->set_view_enabled("lod2.button", !is_nl2sco);
    window->set_view_visible("stems.border", !is_nl2sco);
    window->set_view_visible("leafs.border", !is_nl2sco);
    window->set_view_visible("dxnormalmap.checkbox", !is_nl2sco);
    window->set_view_visible("keepcurrentlods.checkbox", is_nl2sco);
    window->set_view_enabled("alphathreshold.textfield", !settings.alpha_blending);
}

bool TreeToolWindowIntern::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::integer_value_changed)) {
        if (!source->has_identifier("mode.radiogroup")) {
            return false;
        }
        transfer_data(true, "mode.radiogroup");
        refresh_controls();
        return true;
    }
    if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::boolean_value_changed)) {
        if (!source->has_identifier("alphablending.checkbox")) {
            return false;
        }
        transfer_data(true, "alphablending.checkbox");
        refresh_controls();
        return true;
    }
    if (data->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::pressed)) {
        return false;
    }
    if (source->has_identifier("start.button")) {
        start();
        return true;
    }
    if (source->has_identifier("loadsetup.button")) {
        load_setup();
        return true;
    }
    if (source->has_identifier("savesetup.button")) {
        save_setup();
        return true;
    }
    if (source->has_identifier("help.button")) {
        help_requested();
        return true;
    }
    for (std::uint32_t index = 0; index != LOD_COUNT; ++index) {
        if (source->has_identifier(LOD_BUTTON_NAMES[index])) {
            choose_lod_file(index);
            return true;
        }
    }
    if (source->has_identifier("output.button")) {
        choose_output_folder();
        return true;
    }
    return false;
}

void TreeToolWindowIntern::start() {
    auto const* const window_object = static_cast<engine::gui::GUIObject const*>(this);
    ConversionScope conversion(window_object->text);
    if (transfer_data(true, nullptr)) {
        conversion.value.settings = settings;
        conversion.value.use_tool();
    }
}

void TreeToolWindowIntern::choose_lod_file(std::uint32_t index) {
    if (index > 2) {
        return;
    }
    ChosenFiles chosen;
    auto const is_dbo = settings.mode == TreeToolMode::tree_it;
    auto const* const title = is_dbo ? "Select .dbo File" : "Select .nl2sco File";
    auto const* const filter = is_dbo ? "Tree It Dark Basic Object (*.dbo)|*.dbo||" : "NL2 Scene Object (*.nl2sco)|*.nl2sco||";
    bool accepted = false;
    engine::gui::FileDialogFlag const flags{};
    {
        engine::FilePath const directory;
        accepted = choose_existing_files(title, "", "a6cb96d7-7aef-11f1-8cca-bcfce7189687", &directory, filter, &chosen.files, nullptr, &flags);
    }
    if (!accepted) {
        return;
    }
    settings.lod_paths[index].assign(chosen.files[0]);
    std::string name("lod");
    name.append(std::to_string(static_cast<std::int32_t>(index)));
    name.append(".textfield");
    transfer_data(false, name.c_str());
}

void TreeToolWindowIntern::choose_output_folder() {
    engine::FilePath chosen;
    bool accepted = false;
    {
        engine::FilePath const initial;
        accepted = choose_folder_dialog("Select Output Folder", "f87d1493-fc4b-43d1-a4e4-9066aefc00b5", &initial, &chosen);
    }
    if (!accepted) {
        return;
    }
    settings.output_folder.assign(chosen);
    transfer_data(false, "output.textfield");
}

void TreeToolWindowIntern::read_setup(engine::JobState& job, engine::XMLTagElement const* setup, engine::FilePath const& directory) {
    setup->get_tag_bool("gensprite", settings.generate_sprite);
    setup->get_tag_bool("genspritenormalmap", settings.generate_sprite_normal_map);
    setup->get_tag_bool("withtopview", settings.with_top_view);
    setup->get_tag_bool("autoplantcompatible", settings.auto_plant);
    setup->get_tag_bool("fixsimplelightingnormals", settings.fix_simple_lighting_normals);
    double value = 0.0;
    if (setup->get_tag_double("fixsimplelightingnormalssstrength", value)) {
        settings.fix_simple_lighting_normals_strength = static_cast<float>(value);
    }
    if (!setup->get_tag_int32("supersamplingmultiplier", settings.super_sampling)) {
        settings.super_sampling = MAXIMUM_SUPER_SAMPLING;
    }
    settings.super_sampling = std::clamp(settings.super_sampling, MINIMUM_SUPER_SAMPLING, MAXIMUM_SUPER_SAMPLING);
    if (!setup->get_tag_int32("numocclusionrays", settings.occlusion_ray_count)) {
        settings.occlusion_ray_count = 0;
    }
    settings.occlusion_ray_count = std::clamp(settings.occlusion_ray_count, 0, MAXIMUM_OCCLUSION_RAYS);
    if (setup->get_tag_double("ambientscale", value)) {
        settings.ambient_scale = static_cast<float>(value);
    }
    if (setup->get_tag_double("ambientbias", value)) {
        settings.ambient_bias = static_cast<float>(value);
    }
    settings.occlusion_scale = setup->get_tag_double("occlusionscale", value) ? static_cast<float>(value) : 1.7f;
    settings.occlusion_threshold = setup->get_tag_double("occlusionthreshold", value) ? static_cast<float>(value) : 0.65f;
    std::string text;
    if (setup->get_tag_text("lod0", text)) {
        directory.resolve_relative(engine::FilePath(text), settings.lod_paths[0]);
    }
    if (setup->get_tag_text("outputfolder", text)) {
        directory.resolve_relative(engine::FilePath(text), settings.output_folder);
    }
    if (setup->get_tag_text("resolution", text)) {
        auto const index = name_index(RESOLUTION_NAMES, text);
        if (index < 0) {
            engine::add_job_warning_formatted(job, "%s", ("Unknown resolution: " + text).c_str());
        } else {
            settings.sprite_resolution = index;
        }
    }
    if (!setup->get_tag_text("mode", text)) {
        transfer_data(false, nullptr);
        return;
    }
    settings.mode = text == "nl2sco" ? TreeToolMode::nl2sco : TreeToolMode::tree_it;
    if (settings.mode == TreeToolMode::nl2sco) {
        if (!setup->get_tag_bool("keepcurrentlods", settings.keep_current_lods)) {
            settings.keep_current_lods = false;
        }
        transfer_data(false, nullptr);
        return;
    }
    for (std::int32_t index = 1; index != static_cast<std::int32_t>(LOD_COUNT); ++index) {
        auto& lod_path = settings.lod_paths[static_cast<std::size_t>(index)];
        lod_path.clear();
        if (setup->get_tag_text(lod_tag_name(index).c_str(), text)) {
            directory.resolve_relative(engine::FilePath(text), lod_path);
        }
    }
    setup->get_tag_bool("normalmapdxformat", settings.dx_normal_map);
    setup->get_tag_bool("collisionforstems", settings.collision_detection);
    setup->get_tag_bool("leaftexturewrap", settings.leaf_texture_wrap);
    setup->get_tag_bool("translucenthack", settings.subsurface_scattering);
    setup->get_tag_bool("recomputeleafnormals", settings.recompute_normals);
    setup->get_tag_bool("leafalphablending", settings.alpha_blending);
    if (setup->get_tag_text("doublesidedleaflighting", text)) {
        auto const index = name_index(LIGHTING_NAMES, text);
        if (index < 0) {
            job.add_error(("Unknown dbl-sided leaf lighting: " + text).c_str());
        } else {
            settings.lighting_mode = static_cast<TreeToolLightingMode>(index);
        }
    }
    if (setup->get_tag_double("alphatestthreshold", value)) {
        settings.alpha_threshold = static_cast<float>(value);
    }
    settings.stem_color_set = 0;
    if (setup->get_tag_text("applycolortostems", text)) {
        auto const index = name_index(STEM_COLOR_NAMES, text);
        if (index < 0) {
            job.add_error(("Unknown apply color to stems mode: " + text).c_str());
        } else {
            settings.stem_color_set = index;
        }
    }
    settings.leaf_color_set = 0;
    if (setup->get_tag_text("applycolortoleafs", text)) {
        auto const index = name_index(LEAF_COLOR_NAMES, text);
        if (index < 0) {
            job.add_error(("Unknown apply color to leafs mode: " + text).c_str());
        } else {
            settings.leaf_color_set = index;
        }
    }
    transfer_data(false, nullptr);
}

void TreeToolWindowIntern::load_setup() {
    engine::FilePath proposed(settings.setup_path);
    if (proposed.text.empty()) {
        proposed = engine::FilePath(SETUP_FILE_NAME);
    }
    ChosenFiles chosen;
    engine::gui::FileDialogFlag const flags{};
    if (!choose_existing_files(SETUP_TITLE_LOAD, SETUP_EXTENSION, SETUP_IDENTIFIER, &proposed, SETUP_FILTER, &chosen.files, nullptr, &flags)) {
        return;
    }
    auto const& path = chosen.files[0];
    engine::JobState job;
    auto const file = job.open_file(path, false);
    if (file == nullptr) {
        return;
    }
    engine::FilePath directory(path);
    directory.reduce_to_directory();
    engine::XMLDocumentScope scope;
    auto const error = scope.document.load(file.get());
    if (error != nullptr) {
        job.add_load_error(error);
        return;
    }
    auto const* const root = scope.document.root.get();
    if (root == nullptr || root->name != "root") {
        job.add_path_error_formatted(path, "no <root> tag found");
        return;
    }
    auto const* const setup = root->find_tag_element("treetoolsetup");
    if (setup == nullptr) {
        job.add_path_error_formatted(path, "no <treetoolsetup> tag found");
        return;
    }
    settings = TreeToolSettings{};
    settings.setup_path.assign(path);
    read_setup(job, setup, directory);
}

void TreeToolWindowIntern::write_setup(engine::XMLTagElement* setup, engine::FilePath const& directory) const {
    auto const is_nl2sco = settings.mode == TreeToolMode::nl2sco;
    setup->add_tag_with_text("mode", is_nl2sco ? "nl2sco" : "treeit");
    setup->add_tag_with_bool("gensprite", settings.generate_sprite);
    setup->add_tag_with_bool("genspritenormalmap", settings.generate_sprite_normal_map);
    setup->add_tag_with_bool("withtopview", settings.with_top_view);
    setup->add_tag_with_bool("autoplantcompatible", settings.auto_plant);
    setup->add_tag_with_int32("supersamplingmultiplier", settings.super_sampling);
    setup->add_tag_with_int32("numocclusionrays", settings.occlusion_ray_count);
    setup->add_tag_with_double("occlusionscale", static_cast<double>(settings.occlusion_scale));
    setup->add_tag_with_double("occlusionthreshold", static_cast<double>(settings.occlusion_threshold));
    setup->add_tag_with_double("ambientscale", static_cast<double>(settings.ambient_scale));
    setup->add_tag_with_double("ambientbias", static_cast<double>(settings.ambient_bias));
    setup->add_tag_with_bool("fixsimplelightingnormals", settings.fix_simple_lighting_normals);
    setup->add_tag_with_double("fixsimplelightingnormalssstrength", static_cast<double>(settings.fix_simple_lighting_normals_strength));
    if (static_cast<std::uint32_t>(settings.sprite_resolution) < RESOLUTION_NAMES.size()) {
        setup->add_tag_with_text("resolution", RESOLUTION_NAMES[static_cast<std::size_t>(settings.sprite_resolution)]);
    }
    engine::FilePath relative;
    if (!settings.lod_paths[0].text.empty()) {
        directory.relative_path_to(settings.lod_paths[0], relative, true);
        setup->add_tag_with_text_string("lod0", relative.text);
    }
    if (!settings.output_folder.text.empty()) {
        directory.relative_path_to(settings.output_folder, relative, true);
        setup->add_tag_with_text_string("outputfolder", relative.text);
    }
    if (is_nl2sco) {
        setup->add_tag_with_bool("keepcurrentlods", settings.keep_current_lods);
        return;
    }
    for (std::int32_t index = 1; index != static_cast<std::int32_t>(LOD_COUNT); ++index) {
        auto const& lod_path = settings.lod_paths[static_cast<std::size_t>(index)];
        if (lod_path.text.empty()) {
            continue;
        }
        directory.relative_path_to(lod_path, relative, true);
        setup->add_tag_with_text_string(lod_tag_name(index).c_str(), relative.text);
    }
    setup->add_tag_with_bool("normalmapdxformat", settings.dx_normal_map);
    setup->add_tag_with_bool("collisionforstems", settings.collision_detection);
    setup->add_tag_with_bool("leaftexturewrap", settings.leaf_texture_wrap);
    setup->add_tag_with_bool("translucenthack", settings.subsurface_scattering);
    setup->add_tag_with_bool("recomputeleafnormals", settings.recompute_normals);
    setup->add_tag_with_bool("leafalphablending", settings.alpha_blending);
    if (static_cast<std::uint32_t>(settings.lighting_mode) < LIGHTING_NAMES.size()) {
        setup->add_tag_with_text("doublesidedleaflighting", LIGHTING_NAMES[static_cast<std::size_t>(settings.lighting_mode)]);
    }
    setup->add_tag_with_double("alphatestthreshold", static_cast<double>(settings.alpha_threshold));
    if (static_cast<std::uint32_t>(settings.stem_color_set) < STEM_COLOR_NAMES.size()) {
        setup->add_tag_with_text("applycolortostems", STEM_COLOR_NAMES[static_cast<std::size_t>(settings.stem_color_set)]);
    }
    if (static_cast<std::uint32_t>(settings.leaf_color_set) < LEAF_COLOR_NAMES.size()) {
        setup->add_tag_with_text("applycolortoleafs", LEAF_COLOR_NAMES[static_cast<std::size_t>(settings.leaf_color_set)]);
    }
}

void TreeToolWindowIntern::save_setup() {
    if (!transfer_data(true, nullptr)) {
        return;
    }
    engine::FilePath proposed(settings.setup_path);
    if (proposed.text.empty()) {
        proposed.assign(default_browser_directory());
        proposed.append_component(SETUP_FILE_NAME);
    }
    engine::FilePath path;
    if (!choose_file(SETUP_TITLE_SAVE, SETUP_EXTENSION, SETUP_IDENTIFIER, &proposed, SETUP_FILTER, &path, nullptr)) {
        return;
    }
    engine::JobState job;
    auto const file = engine::open_normal_file(path);
    if (file != nullptr) {
        engine::XMLDocument document;
        document.latin1 = false;
        engine::FilePath directory(path);
        directory.reduce_to_directory();
        auto* const root = document.create_root("root");
        write_setup(root->add_tag_element("treetoolsetup"), directory);
        document.format("  ");
        auto const error = document.save(file.get());
        if (error == nullptr) {
            settings.setup_path.assign(path);
        } else {
            job.add_error_object("Cannot save setup-file", error);
        }
    }
    engine::show_job_messages(&job, 10);
}

void TreeToolWindowIntern::exchange_data(engine::gui::DataExchange* exchange) {
    auto mode_value = settings.mode == TreeToolMode::nl2sco ? 1 : 0;
    exchange->integer("mode.radiogroup", &mode_value);
    settings.mode = mode_value == 1 ? TreeToolMode::nl2sco : TreeToolMode::tree_it;
    exchange->check_box("collisiondetection.checkbox", &settings.collision_detection);
    exchange->check_box("leaftexwrap.checkbox", &settings.leaf_texture_wrap);
    exchange->check_box("dxnormalmap.checkbox", &settings.dx_normal_map);
    exchange->check_box("keepcurrentlods.checkbox", &settings.keep_current_lods);
    exchange->check_box("fixsimplelightingnormals.checkbox", &settings.fix_simple_lighting_normals);
    exchange->float_value("fixsimplelightingnormalsfactor.textfield", &settings.fix_simple_lighting_normals_strength);
    exchange->check_box("gensprite.checkbox", &settings.generate_sprite);
    exchange->check_box("genspritenormalmap.checkbox", &settings.generate_sprite_normal_map);
    exchange->check_box("sss.checkbox", &settings.subsurface_scattering);
    exchange->check_box("recomputenormals.checkbox", &settings.recompute_normals);
    exchange->check_box("withtopview.checkbox", &settings.with_top_view);
    exchange->check_box("autoplant.checkbox", &settings.auto_plant);
    exchange->float_value("alphathreshold.textfield", &settings.alpha_threshold);
    exchange->check_box("alphablending.checkbox", &settings.alpha_blending);
    exchange->integer("supersampling.textfield", &settings.super_sampling);
    exchange->integer("numocclusionrays.textfield", &settings.occlusion_ray_count);
    if (exchange->direction == engine::gui::DataExchangeDirection::from_controls) {
        settings.super_sampling = std::clamp(settings.super_sampling, MINIMUM_SUPER_SAMPLING, MAXIMUM_SUPER_SAMPLING);
        settings.occlusion_ray_count = std::clamp(settings.occlusion_ray_count, 0, MAXIMUM_OCCLUSION_RAYS);
    }
    exchange->float_value("ambientscale.textfield", &settings.ambient_scale);
    exchange->float_value("ambientbias.textfield", &settings.ambient_bias);
    exchange->float_value("occlusionscale.textfield", &settings.occlusion_scale);
    exchange->float_value("occlusionthreshold.textfield", &settings.occlusion_threshold);
    settings.lighting_mode = static_cast<TreeToolLightingMode>(
        exchange_choice(exchange, "lightingmode.combobox", lighting_modes, lighting_mode_mappings, static_cast<std::int32_t>(settings.lighting_mode)));
    settings.leaf_color_set = exchange_choice(exchange, "colorsetleafs.combobox", leaf_color_sets, leaf_color_set_mappings, settings.leaf_color_set);
    settings.stem_color_set = exchange_choice(exchange, "colorsetstems.combobox", stem_color_sets, stem_color_set_mappings, settings.stem_color_set);
    settings.sprite_resolution =
        exchange_choice(exchange, "spriteresolution.combobox", sprite_resolutions, sprite_resolution_mappings, settings.sprite_resolution);
    {
        engine::FilePath const base;
        exchange->path("lod0.textfield", base, &settings.lod_paths[0], lod0_path_flags);
    }
    {
        engine::FilePath const base;
        exchange->path("lod1.textfield", base, &settings.lod_paths[1], lod_path_flags);
    }
    {
        engine::FilePath const base;
        exchange->path("lod2.textfield", base, &settings.lod_paths[2], lod_path_flags);
    }
    {
        engine::FilePath const base;
        exchange->path("output.textfield", base, &settings.output_folder, lod0_path_flags);
    }
}

TreeToolWindow::TreeToolWindow() : intern(new TreeToolWindowIntern()) {
}

TreeToolWindow::~TreeToolWindow() {
    if (is_open()) {
        intern->hide();
    }
}

bool TreeToolWindow::is_open() const {
    return intern->shown && !intern->fading_out;
}

void TreeToolWindow::show() {
    intern->show();
}

}
