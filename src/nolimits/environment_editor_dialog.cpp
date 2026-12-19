#include "nolimits/environment_editor_dialog.hpp"

#include "engine/allege.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/canvas_view.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_message_dialog.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/list_item.hpp"
#include "engine/gui/list_view.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "engine/key_code.hpp"
#include "engine/scalar_math.hpp"
#include "engine/spline.hpp"
#include "engine/text_format.hpp"
#include "nolimits/background.hpp"
#include "nolimits/background_plant_browser.hpp"
#include "nolimits/coaster_properties_dialog.hpp"
#include "nolimits/commands/park_set_environment_path_command.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/editor_scenery_commands.hpp"
#include "nolimits/environment_background_layer_dialog.hpp"
#include "nolimits/environment_browser.hpp"
#include "nolimits/environment_river_generator_dialog.hpp"
#include "nolimits/environment_settings_dialog.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/menu_shortcuts.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/texture_browser.hpp"
#include "nolimits/unit_system_calls.hpp"
#include "nolimits/weather.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <new>
#include <span>
#include <string>
#include <vector>

namespace nolimits {
namespace {
constexpr std::size_t MAXIMUM_DISPLAYED_PATH_LENGTH = 0x38;
constexpr std::size_t MAXIMUM_OBJECT_COUNT = 0x7ffffffe;
constexpr std::size_t MAXIMUM_BACKGROUND_LAYER_COUNT = 0x1000;
constexpr std::int32_t job_message_level = 10;

constexpr std::array ENABLED_WITH_PATH_BEFORE_DYNAMIC_SKY = {
    "saveas.button",
    "path.textfield",
    "preview.textfield",
    "preview.button",
    "description.textfield",
    "skyboxup.textfield",
    "skyboxup.button",
    "skyboxdown.textfield",
    "skyboxdown.button",
    "skyboxsouth.textfield",
    "skyboxsouth.button",
    "skyboxnorth.textfield",
    "skyboxnorth.button",
    "skyboxwest.textfield",
    "skyboxwest.button",
    "skyboxeast.textfield",
    "skyboxeast.button",
    "skyboxupperhalf.checkbox",
    "skyboxcompatmode.checkbox",
    "dynamicsky.checkbox",
};

constexpr std::array ENABLED_WITH_DYNAMIC_SKY = {
    "dynskylatitude.textfield",
    "dynskylongitude.textfield",
    "dynskyhours.textfield",
    "dynskyminutes.textfield",
    "dynskymonth.textfield",
    "dynskyday.textfield",
    "dynskyupperhalf.checkbox",
    "dynskyovercast.textfield",
};

constexpr std::array ENABLED_WITH_PATH_BEFORE_DYNAMIC_CLOUDS = {
    "rendersun.checkbox",
    "sunazimuth.textfield",
    "sunelevation.textfield",
    "sundiffuse.colorfield",
    "sunspecular.colorfield",
    "sunambient.colorfield",
    "enablemoon.checkbox",
    "moonazimuth.textfield",
    "moonelevation.textfield",
    "moonstate.textfield",
    "moonrotation.textfield",
    "moonintensity.textfield",
    "cloudlayer1texture.textfield",
    "cloudlayer1browse.button",
    "cloudlayer1scale.textfield",
    "cloudlayer1scroll.textfield",
    "cloudlayer2texture.textfield",
    "cloudlayer2browse.button",
    "cloudlayer2scale.textfield",
    "cloudlayer2scroll.textfield",
    "windazimuth.textfield",
    "dynamicclouds.checkbox",
    "windspeed.textfield",
    "fogdensity.textfield",
    "fog.colorfield",
    "rainintensity.textfield",
    "snowintensity.textfield",
};

constexpr std::array ENABLED_WITH_DYNAMIC_CLOUDS = {
    "dyncloudcoverage.textfield",
    "dyncloudpersistence.textfield",
    "dyncloudsharpness.textfield",
};

constexpr std::array ENABLED_WITH_PATH_BEFORE_GENERATED_BACKGROUND = {
    "addobject.button",
    "objects.list",
    "generatedbackground.checkbox",
};

constexpr std::array ENABLED_WITH_GENERATED_BACKGROUND = {
    "genbominheight.textfield",
    "genbomaxheight.textfield",
    "genboperlinsize.textfield",
    "genbopersistence.textfield",
    "genboperlinoffsetx.textfield",
    "genboperlinoffsetz.textfield",
    "genbolayers.list",
    "innerfadeslope.textfield",
    "outerfadeslope.textfield",
};

constexpr std::array ENABLED_WITH_GENERATED_BACKGROUND_AFTER_LAYERS = {
    "bgtree1.textfield",
    "browsebgtree1.button",
    "bgtree1.slider",
    "bgtree2.textfield",
    "browsebgtree2.button",
    "bgtree2.slider",
    "bgtree3.textfield",
    "browsebgtree3.button",
    "bgtree3.slider",
    "genborivers.button",
};

}

EnvironmentEditorDialog::EnvironmentEditorDialog() {
    updating_controls = true;
    engine::FilePath const layout_path("base:data/gui/editor/environment/environmenteditorwindow.xml");
    load_path(layout_path, false);
    MenuShortcut{.key = 'n', .modifier = engine::KeyCode::command}.assign_with_hint(*this, "new.button");
    MenuShortcut{.key = 'o', .modifier = engine::KeyCode::command}.assign_with_hint(*this, "open.button");
    MenuShortcut{.key = 's', .modifier = engine::KeyCode::command}.assign_with_hint(*this, "save.button");
    updating_controls = false;
}

EnvironmentEditorDialog::~EnvironmentEditorDialog() = default;

void EnvironmentEditorDialog::help_requested() {
    HelpBrowser::open_page("pages/environmenteditor.html");
}

void EnvironmentEditorDialog::update_controls() {
    auto const previous_updating = updating_controls;
    updating_controls = true;
    Dialog::update_controls();
    update_control_states();
    update_object_list(static_cast<std::int32_t>(environment.objects.size()) - 1);
    update_object_controls();
    environment.scripts.fill_script_list(this, directory, -1, true);
    update_background_layer_buttons();
    update_skybox_labels();
    draw_fade_function();
    if (file_path.text.empty()) {
        auto* const park = Editor::current_park();
        if (park != nullptr && !park->environment_path().text.empty()) {
            engine::JobState job;
            load_environment(job, park->environment_path());
        }
    }
    update_title();
    updating_controls = previous_updating;
}

void EnvironmentEditorDialog::set_modified(bool value) {
    if (modified == value) {
        return;
    }
    modified = value;
    update_title();
}

void EnvironmentEditorDialog::mark_modified() {
    if (!file_path.text.empty() && !updating_controls) {
        set_modified(true);
    }
    update_title();
}

bool EnvironmentEditorDialog::save() {
    if (!transfer_data(true, nullptr)) {
        return true;
    }
    engine::JobState job;
    auto const saved = environment.save(job, file_path);
    if (saved) {
        set_modified(false);
        update_title();
        engine::FilePath const empty;
        open_environment_browser(false, nullptr, empty, false)->add_recent_path(file_path);
    }
    engine::show_job_messages(&job, job_message_level);
    return saved;
}

void EnvironmentEditorDialog::confirm_save_changes() {
    if (!modified || file_path.text.empty()) {
        return;
    }
    auto const buttons = engine::gui::MessageDialogFlag::yes_no;
    if (engine::gui::MessageDialog::show_modal("Save changes?", "The file has changed since the last save. Save now?", &buttons) ==
        engine::gui::DialogResult::answered_yes) {
        save();
    }
}

void EnvironmentEditorDialog::close_file() {
    confirm_save_changes();
    environment.reset_to_defaults();
    file_path.clear();
    directory.clear();
    transfer_data(false, nullptr);
    set_modified(false);
    update_title();
    update_object_list(-1);
    environment.scripts.fill_script_list(this, directory, -1, true);
    update_control_states();
}

void EnvironmentEditorDialog::edit_selected_script() {
    if (environment.scripts.edit_selected_script(this, "Environment Base", directory)) {
        mark_modified();
    }
}

bool EnvironmentEditorDialog::handle_window_event(engine::gui::Window* source, engine::gui::WindowEvent type, std::int32_t argument,
                                                  engine::gui::Variant const* first, engine::gui::Variant const* second) {
    if (type == engine::gui::WindowEvent::close_requested) {
        transfer_data(true, nullptr);
        confirm_save_changes();
    }
    auto const first_copy = *first;
    auto const second_copy = *second;
    return Dialog::handle_window_event(source, type, argument, &first_copy, &second_copy);
}

bool EnvironmentEditorDialog::is_nonempty_local_path(engine::FilePath const& path) {
    if (path.text.empty()) {
        return false;
    }
    if (path.text.c_str()[0] == '/') {
        return true;
    }
    return path.protocol_separator() == -1;
}

void EnvironmentEditorDialog::update_control_states() {
    auto* const window = this;
    auto dynamic_clouds_enabled = false;
    auto dynamic_sky_enabled = false;
    auto generated_background_enabled = false;
    auto const has_path = !file_path.text.empty();
    window->set_view_enabled("closefile.button", has_path);
    window->set_view_enabled("save.button", is_nonempty_local_path(file_path));
    set_enabled_for_all(has_path, ENABLED_WITH_PATH_BEFORE_DYNAMIC_SKY);
    window->get_view_boolean("dynamicsky.checkbox", &dynamic_sky_enabled);
    set_enabled_for_all(dynamic_sky_enabled && has_path, ENABLED_WITH_DYNAMIC_SKY);
    set_enabled_for_all(has_path, ENABLED_WITH_PATH_BEFORE_DYNAMIC_CLOUDS);
    window->get_view_boolean("dynamicclouds.checkbox", &dynamic_clouds_enabled);
    set_enabled_for_all(dynamic_clouds_enabled && has_path, ENABLED_WITH_DYNAMIC_CLOUDS);
    set_enabled_for_all(has_path, ENABLED_WITH_PATH_BEFORE_GENERATED_BACKGROUND);
    window->get_view_boolean("generatedbackground.checkbox", &generated_background_enabled);
    set_enabled_for_all(generated_background_enabled && has_path, ENABLED_WITH_GENERATED_BACKGROUND);
    if (generated_background_enabled && has_path) {
        update_background_layer_buttons();
    } else {
        update_background_layer_list(-1);
    }
    set_enabled_for_all(generated_background_enabled && has_path, ENABLED_WITH_GENERATED_BACKGROUND_AFTER_LAYERS);
}

void EnvironmentEditorDialog::update_object_list(std::int32_t selection) {
    engine::FilePath relative;
    auto const list = find_list_view("objects.list");
    if (list.get() == nullptr) {
        return;
    }
    auto const previous_updating = updating_controls;
    updating_controls = true;
    list->clear_items(false);
    ASSERT(environment.objects.size() <= MAXIMUM_OBJECT_COUNT);
    for (auto const& object : environment.objects) {
        directory.relative_path_via_original(object.path, relative);
        std::string text;
        relative.get_text(text);
        list->add_text_item(text.c_str(), false);
    }
    list->set_selected_index(selection, false);
    list->layout();
    update_object_controls();
    updating_controls = previous_updating;
}

void EnvironmentEditorDialog::update_object_controls() {
    if (updating_object_controls) {
        return;
    }
    auto const list = find_list_view("objects.list");
    if (list.get() == nullptr) {
        return;
    }
    auto* const window = this;
    auto const previous_updating = updating_controls;
    updating_controls = true;
    auto const previous_updating_object = updating_object_controls;
    updating_object_controls = true;
    auto const index = list->selected_index();
    bool enabled = false;
    bool height_enabled = true;
    if (index >= 0 && environment.objects.size() > static_cast<std::size_t>(index)) {
        auto const& object = environment.objects[static_cast<std::size_t>(index)];
        auto const auto_height = object.auto_height;
        height_enabled = auto_height == 0;
        window->set_view_numeric("objectazimuth.textfield", static_cast<double>(object.placement[0]));
        window->set_view_numeric("objectdistance.textfield", unit_system().get()->length_to_unit(static_cast<double>(object.placement[1])));
        window->set_view_boolean("objectlockonbgterrain.checkbox", object.auto_height);
        auto height = 0.0;
        if (auto_height == 0) {
            height = unit_system().get()->length_to_unit(static_cast<double>(object.placement[2]));
        }
        window->set_view_numeric("objectheight.textfield", height);
        window->set_view_numeric("objectrotation.textfield", static_cast<double>(object.placement[3]));
        enabled = true;
    } else {
        window->set_view_numeric("objectazimuth.textfield", 0.0);
        window->set_view_numeric("objectdistance.textfield", 0.0);
        window->set_view_boolean("objectlockonbgterrain.checkbox", false);
        window->set_view_numeric("objectheight.textfield", 0.0);
        window->set_view_numeric("objectrotation.textfield", 0.0);
    }
    auto const controls_enabled = enabled && !file_path.text.empty();
    window->set_view_enabled("removeobject.button", controls_enabled);
    window->set_view_enabled("objectazimuth.textfield", controls_enabled);
    window->set_view_enabled("objectdistance.textfield", controls_enabled);
    window->set_view_enabled("objectlockonbgterrain.checkbox", controls_enabled);
    window->set_view_enabled("objectheight.textfield", controls_enabled && height_enabled);
    window->set_view_enabled("objectrotation.textfield", controls_enabled);
    updating_object_controls = previous_updating_object;
    updating_controls = previous_updating;
}

void EnvironmentEditorDialog::apply_object_controls() {
    auto const list = find_list_view("objects.list");
    if (list.get() == nullptr) {
        return;
    }
    if (updating_object_controls) {
        return;
    }
    auto const index = list->selected_index();
    if (index < 0) {
        return;
    }
    auto* const window = this;
    auto* const objects = environment.objects.data();
    if (!(environment.objects.size() > static_cast<std::size_t>(static_cast<std::uint32_t>(index)))) {
        return;
    }
    auto& object = objects[static_cast<std::uint32_t>(index)];
    float value = 0;
    window->get_view_float("objectazimuth.textfield", &value);
    object.placement[0] = value;
    value = 0;
    window->get_view_float("objectdistance.textfield", &value);
    object.placement[1] = static_cast<float>(unit_system().get()->length_from_unit(static_cast<double>(value)));
    object.auto_height = false;
    window->get_view_boolean("objectlockonbgterrain.checkbox", &object.auto_height);
    float height = 0;
    if (!object.auto_height) {
        value = 0;
        window->get_view_float("objectheight.textfield", &value);
        height = static_cast<float>(unit_system().get()->length_from_unit(static_cast<double>(value)));
    }
    object.placement[2] = height;
    value = 0;
    window->get_view_float("objectrotation.textfield", &value);
    object.placement[3] = value;
}

void EnvironmentEditorDialog::update_background_layer_buttons() {
    auto const list = find_list_view("genbolayers.list");
    if (list.get() == nullptr) {
        return;
    }
    auto const previous_updating = updating_controls;
    updating_controls = true;
    auto generated_background = false;
    get_view_boolean("generatedbackground.checkbox", &generated_background);
    auto remove_enabled = false;
    auto settings_enabled = false;
    if (generated_background) {
        if (list->selected_index() != -1) {
            remove_enabled = environment.background_layers.size() > 1;
        }
        settings_enabled = list->selected_index() != -1;
    }
    set_view_enabled("genboaddlayer.button", generated_background);
    set_view_enabled("genboremovelayer.button", remove_enabled);
    set_view_enabled("genbolayersettings.button", settings_enabled);
    updating_controls = previous_updating;
}

void EnvironmentEditorDialog::update_background_layer_list(std::int32_t selection) {
    std::string text;
    auto const list = find_list_view("genbolayers.list");
    if (list.get() == nullptr) {
        return;
    }
    auto const previous_updating = updating_controls;
    updating_controls = true;
    list->clear_items(false);
    auto const count = environment.background_layers.size();
    ASSERT(count <= MAXIMUM_BACKGROUND_LAYER_COUNT);
    for (std::int32_t index = 1; static_cast<std::size_t>(index) <= count; ++index) {
        engine::format_text(text, "Layer%d", index);
        list->add_text_item(text.c_str(), false);
    }
    list->set_selected_index(selection, false);
    list->layout();
    update_background_layer_buttons();
    updating_controls = previous_updating;
}

void EnvironmentEditorDialog::update_skybox_labels() {
    auto rotated = false;
    if (!get_view_boolean("skyboxcompatmode.checkbox", &rotated)) {
        return;
    }
    auto const* const north = rotated ? "Skybox Front" : "Skybox North";
    auto const* const south = rotated ? "Skybox Back" : "Skybox South";
    auto const* const east = rotated ? "Skybox Left" : "Skybox East";
    auto const* const west = rotated ? "Skybox Right" : "Skybox West";
    set_view_text("skyboxnorth.label", north);
    set_view_text("skyboxsouth.label", south);
    set_view_text("skyboxeast.label", east);
    set_view_text("skyboxwest.label", west);
}

void EnvironmentEditorDialog::draw_fade_function() {
    auto const canvas = find_canvas_view("fadefunction.canvas");
    if (canvas.get() == nullptr) {
        return;
    }
    std::array<float, 2> slopes = {};
    get_view_float("innerfadeslope.textfield", &slopes[1]);
    get_view_float("outerfadeslope.textfield", &slopes[0]);
    auto graphics = canvas->create_graphics();
    if (graphics == nullptr) {
        return;
    }
    auto const width = canvas->rect.width;
    auto const height = canvas->rect.height;
    auto const last_column = width - 1;
    if (last_column >= 0) {
        graphics->set_color(0xffffffff);
        engine::gui::Rect const area{.x = 0, .y = 0, .width = width, .height = height};
        graphics->fill_rect(&area);
        if (width >= 2) {
            graphics->set_color(0xff000000);
            std::vector<engine::Vector2<float>> points;
            points.reserve(static_cast<std::size_t>(width));
            auto const column_divisor = static_cast<float>(last_column);
            auto const last_row = height - 1;
            auto const row_multiplier = static_cast<float>(last_row);
            for (std::int32_t column = 0; column != width; ++column) {
                auto const column_value = static_cast<float>(column);
                auto const step = engine::unit_clamped(engine::Spline::interpolate_hermite(column_value / column_divisor, 0.0f, 1.0f, slopes[1], slopes[0]));
                auto const scaled = step * row_multiplier;
                auto const bias = !(scaled >= 0.0f) ? -0.49999988f : 0.5f;
                auto const row = static_cast<std::int32_t>(scaled + bias);
                points.push_back({.x = column_value + 0.5f, .y = static_cast<float>(static_cast<double>(last_row - row) + 0.5)});
            }
            if (!points.empty()) {
                graphics->draw_antialiased_polyline(points.data(), points.size(), false);
            }
        }
    }
    canvas->present_graphics(graphics, nullptr);
}

void EnvironmentEditorDialog::update_title() {
    if (file_path.text.empty()) {
        set_title_text("Environment Editor");
        return;
    }
    std::string text;
    file_path.get_text(text);
    if (text.size() >= MAXIMUM_DISPLAYED_PATH_LENGTH) {
        engine::FilePath name;
        file_path.get_file_name(name.text);
        name.get_text(text);
    }
    std::string title = "Environment Editor - ";
    title.append(text.data(), text.size());
    if (modified) {
        title.push_back('*');
    }
    set_title(title);
}

namespace {
constexpr std::size_t MAXIMUM_OBJECT_INSERT_COUNT = 0x7ffffffd;

constexpr std::size_t MAXIMUM_BACKGROUND_LAYER_INSERT_COUNT = 0xfff;

constexpr std::size_t MINIMUM_LAYER_COUNT_FOR_REMOVAL = 2;

constexpr std::array DEFAULT_OBJECT_PLACEMENT = {0.0f, 1087.0f, 0.0f, 0.0f};

constexpr std::array SKYBOX_TEXTURE_NAMES = {
    "skyboxup.textfield", "skyboxdown.textfield", "skyboxnorth.textfield", "skyboxsouth.textfield", "skyboxwest.textfield", "skyboxeast.textfield",
};

bool names_local_path(engine::FilePath const& path) {
    if (path.text.c_str()[0] == '/') {
        return true;
    }
    return path.protocol_separator() == -1;
}
}

bool EnvironmentEditorDialog::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    switch (data->type) {
    case static_cast<std::uint8_t>(engine::gui::ViewEvent::integer_value_changed):
    case static_cast<std::uint8_t>(engine::gui::ViewEvent::string_value_changed):
    case static_cast<std::uint8_t>(engine::gui::ViewEvent::foreground_color_changed):
        mark_modified();
        return false;
    case static_cast<std::uint8_t>(engine::gui::ViewEvent::boolean_value_changed): {
        auto handled = true;
        if (source->has_identifier("dynamicsky.checkbox") || source->has_identifier("dynamicclouds.checkbox") ||
            source->has_identifier("generatedbackground.checkbox")) {
            update_control_states();
        } else if (source->has_identifier("skyboxcompatmode.checkbox")) {
            update_skybox_labels();
        } else if (source->has_identifier("objectlockonbgterrain.checkbox")) {
            apply_object_controls();
            update_object_controls();
        } else {
            handled = false;
        }
        mark_modified();
        return handled;
    }
    case static_cast<std::uint8_t>(engine::gui::ViewEvent::numeric_value_changed): {
        auto handled = true;
        if (source->has_identifier("innerfadeslope.textfield") || source->has_identifier("outerfadeslope.textfield")) {
            draw_fade_function();
        } else if (source->has_identifier("objectazimuth.textfield") || source->has_identifier("objectdistance.textfield") ||
                   source->has_identifier("objectheight.textfield") || source->has_identifier("objectrotation.textfield")) {
            apply_object_controls();
        } else {
            handled = false;
        }
        mark_modified();
        return handled;
    }
    case static_cast<std::uint8_t>(engine::gui::ViewEvent::selection_changed):
        if (source->has_identifier("objects.list")) {
            update_object_controls();
            return true;
        }
        if (source->has_identifier("scripts.list")) {
            environment.scripts.update_script_buttons(this, directory, true);
            return true;
        }
        if (source->has_identifier("genbolayers.list")) {
            update_background_layer_buttons();
            return true;
        }
        return false;
    case static_cast<std::uint8_t>(engine::gui::ViewEvent::item_double_clicked):
        if (source->has_identifier("genbolayers.list")) {
            edit_background_layer();
            return true;
        }
        if (source->has_identifier("scripts.list")) {
            edit_selected_script();
            return true;
        }
        return false;
    default:
        return false;
    }
}

bool EnvironmentEditorDialog::handle_pressed(engine::gui::GUIObject* source) {
    auto* const window = this;
    if (source->has_identifier("new.button")) {
        new_environment();
        return true;
    }
    if (source->has_identifier("closefile.button")) {
        close_file();
        return true;
    }
    if (source->has_identifier("open.button")) {
        std::vector<engine::FilePath> chosen;
        engine::FilePath base;
        auto* const park = Editor::current_park();
        char const* category = nullptr;
        if (park != nullptr) {
            base = park_file_path();
            category = "Park Base";
        }
        auto* const browser = open_environment_browser(true, category, base, park != nullptr);
        if (browser->run(&chosen, false) == engine::gui::DialogResult::accepted && !chosen.empty()) {
            engine::JobState job;
            load_environment(job, chosen.front());
            engine::show_job_messages(&job, job_message_level);
        }
        return true;
    }
    if (source->has_identifier("save.button")) {
        save();
        return true;
    }
    if (source->has_identifier("saveas.button")) {
        save_environment_as();
        return true;
    }
    if (source->has_identifier("preview.button")) {
        browse_texture("preview.textfield");
        return true;
    }
    if (source->has_identifier("cloudlayer1browse.button")) {
        browse_texture("cloudlayer1texture.textfield");
        return true;
    }
    if (source->has_identifier("cloudlayer2browse.button")) {
        browse_texture("cloudlayer2texture.textfield");
        return true;
    }
    if (source->has_identifier("addobject.button")) {
        add_object();
        return true;
    }
    if (source->has_identifier("removeobject.button")) {
        remove_object();
        return true;
    }
    if (source->has_identifier("browsebgtree1.button")) {
        browse_background_plant(0);
        return true;
    }
    if (source->has_identifier("browsebgtree2.button")) {
        browse_background_plant(1);
        return true;
    }
    if (source->has_identifier("browsebgtree3.button")) {
        browse_background_plant(2);
        return true;
    }
    if (source->has_identifier("addscriptdesc.button")) {
        environment.scripts.add_description(window, "Environment Base", directory);
        mark_modified();
        return true;
    }
    if (source->has_identifier("addscriptdescfile.button")) {
        environment.scripts.add_description_file(window, "Environment Base", directory);
        mark_modified();
        return true;
    }
    if (source->has_identifier("scriptsettings.button")) {
        edit_selected_script();
        return true;
    }
    if (source->has_identifier("removescript.button")) {
        environment.scripts.remove_selected_script(window, directory);
        mark_modified();
        return true;
    }
    if (source->has_identifier("genboaddlayer.button")) {
        add_background_layer();
        return true;
    }
    if (source->has_identifier("genboremovelayer.button")) {
        remove_background_layer();
        return true;
    }
    if (source->has_identifier("genbolayersettings.button")) {
        edit_background_layer();
        return true;
    }
    if (source->has_identifier("genborivers.button")) {
        generate_rivers();
        return true;
    }
    if (source->has_identifier("skyboxup.button")) {
        browse_skybox_face(0);
        return true;
    }
    if (source->has_identifier("skyboxdown.button")) {
        browse_skybox_face(1);
        return true;
    }
    if (source->has_identifier("skyboxnorth.button")) {
        browse_skybox_face(2);
        return true;
    }
    if (source->has_identifier("skyboxsouth.button")) {
        browse_skybox_face(3);
        return true;
    }
    if (source->has_identifier("skyboxwest.button")) {
        browse_skybox_face(4);
        return true;
    }
    if (source->has_identifier("skyboxeast.button")) {
        browse_skybox_face(5);
        return true;
    }
    return false;
}

bool EnvironmentEditorDialog::load_environment(engine::JobState& job, engine::FilePath const& path) {
    Environment loaded;
    auto const succeeded = loaded.load(job, path);
    if (!succeeded) {
        return false;
    }
    environment.assign(loaded);
    file_path.assign(path);
    file_path.get_directory(directory);
    transfer_data(false, nullptr);
    update_object_list(-1);
    environment.scripts.fill_script_list(this, directory, -1, true);
    update_control_states();
    update_background_layer_list(-1);
    draw_fade_function();
    set_modified(false);
    update_title();
    return true;
}

void EnvironmentEditorDialog::new_environment() {
    engine::FilePath chosen;
    engine::FilePath candidate;
    if (is_nonempty_local_path(directory)) {
        candidate.assign(directory);
    } else {
        auto use_park_path = false;
        if (auto* const park = Editor::current_park(); park != nullptr) {
            auto const base = park_file_path();
            if (!base.text.empty()) {
                use_park_path = names_local_path(park->park_file());
            }
        }
        if (use_park_path) {
            auto base = park_file_path();
            candidate.assign_moved(base);
        } else {
            candidate.assign(default_browser_directory());
        }
    }
    candidate.append_component("New");
    candidate.append(".nl2env");
    if (!choose_file("New Environment", ".nl2env", "nolimits::browseenvironment", &candidate, environment_file_filter(), &chosen, nullptr)) {
        return;
    }
    environment.reset_to_defaults();
    file_path.assign(chosen);
    file_path.get_directory(directory);
    transfer_data(false, nullptr);
    mark_modified();
    update_object_list(-1);
    environment.scripts.fill_script_list(this, directory, -1, true);
    update_control_states();
}

void EnvironmentEditorDialog::save_environment_as() {
    engine::FilePath chosen;
    auto const loader = create_environment_preview_loader();
    engine::FilePath base;
    char const* identifier = nullptr;
    if (Editor::current_park() != nullptr) {
        base = park_file_path();
        base.append_component("newenv");
        base.append(".nl2env");
    } else {
        identifier = "nolimits::browseenvironment";
    }
    if (!choose_file("Save Environment File", ".nl2env", identifier, &base, environment_file_filter(), &chosen, loader.get())) {
        return;
    }
    file_path.assign(chosen);
    file_path.get_directory(directory);
    transfer_data(false, "path.textfield");
    if (save()) {
        engine::FilePath const empty;
        open_environment_browser(false, nullptr, empty, false)->add_recent_path(file_path);
    }
    set_modified(false);
    update_title();
    auto* const editor = editor_instance.get();
    if (editor == nullptr || editor->park == nullptr) {
        return;
    }
    auto* const park = editor->park.get();
    if (park->read_only || park_package != nullptr || park->environment_path().text == file_path.text) {
        return;
    }
    auto const question_buttons =
        engine::gui::MessageDialogFlag::yes_no | engine::gui::MessageDialogFlag::question_icon | engine::gui::MessageDialogFlag::first_default;
    if (engine::gui::MessageDialog::show_modal("Environment", "Should the environment file be assigned to the current park?", &question_buttons) !=
        engine::gui::DialogResult::answered_yes) {
        return;
    }
    auto const command = ParkSetEnvironmentPathCommand::create(park, file_path);
    engine::JobState job;
    editor->execute_command(&job, command.get());
    auto const notice_buttons = engine::gui::MessageDialogFlag::ok | engine::gui::MessageDialogFlag::info_icon;
    engine::gui::MessageDialog::show_modal("Environment", "Please reload the park for the change to take effect.", &notice_buttons);
}

void EnvironmentEditorDialog::browse_texture(char const* name) {
    engine::FilePath current;
    std::vector<engine::FilePath> chosen;
    auto* const browser = open_texture_browser("Environment Base", &directory, true, true, false, false);
    get_view_path(name, directory, &current);
    if (!current.text.empty()) {
        chosen.push_back(current);
    }
    if (browser->run(&chosen, false) == engine::gui::DialogResult::accepted && !chosen.empty()) {
        set_view_path(name, directory, chosen.front(), false, false);
    }
}

void EnvironmentEditorDialog::browse_skybox_face(std::int32_t index) {
    if (static_cast<std::uint32_t>(index) > SKYBOX_TEXTURE_NAMES.size() - 1) {
        browse_texture(nullptr);
        return;
    }
    browse_texture(SKYBOX_TEXTURE_NAMES[static_cast<std::size_t>(index)]);
}

void EnvironmentEditorDialog::browse_background_plant(std::int32_t index) {
    if (static_cast<std::uint32_t>(index) > 2) {
        return;
    }
    engine::FilePath current;
    std::vector<engine::FilePath> chosen;
    std::array<char, 0x100> name;
    std::snprintf(name.data(), name.size(), "bgtree%d.textfield", index + 1);
    auto* const browser = open_background_plant_browser("Environment Base", directory, true);
    get_view_path(name.data(), directory, &current);
    if (!current.text.empty()) {
        chosen.push_back(current);
    }
    if (browser->run(&chosen, false) == engine::gui::DialogResult::accepted && !chosen.empty()) {
        set_view_path(name.data(), directory, chosen.front(), false, false);
    }
}

void EnvironmentEditorDialog::add_object() {
    if (environment.objects.size() > MAXIMUM_OBJECT_INSERT_COUNT) {
        return;
    }
    std::vector<engine::FilePath> chosen;
    auto* const browser = open_scene_object_browser("Environment Base", directory, true, false);
    if (browser->run(&chosen, false) != engine::gui::DialogResult::accepted || chosen.empty()) {
        return;
    }
    engine::FilePath relative;
    if (!directory.make_relative_checked(chosen.front(), relative, false)) {
        return;
    }
    auto const count = environment.objects.size();
    EnvironmentObject object;
    object.placement = DEFAULT_OBJECT_PLACEMENT;
    object.auto_height = true;
    object.path.assign(chosen.front());
    environment.objects.emplace_back(object);
    update_object_list(static_cast<std::int32_t>(count));
    mark_modified();
}

void EnvironmentEditorDialog::remove_object() {
    auto const list = find_list_view("objects.list");
    if (list.get() == nullptr) {
        return;
    }
    auto const index = list->selected_index();
    if (index == -1) {
        return;
    }
    environment.objects.erase(environment.objects.begin() + index);
    auto const new_count = environment.objects.size();
    update_object_list(index - (new_count == static_cast<std::size_t>(index) ? 1 : 0));
    mark_modified();
}

void EnvironmentEditorDialog::add_background_layer() {
    if (environment.background_layers.size() > MAXIMUM_BACKGROUND_LAYER_INSERT_COUNT) {
        return;
    }
    EnvironmentBackgroundLayer layer;
    environment.background_layers.emplace_back(layer);
    update_background_layer_list(static_cast<std::int32_t>(environment.background_layers.size()) - 1);
    mark_modified();
}

void EnvironmentEditorDialog::remove_background_layer() {
    auto const list = find_list_view("genbolayers.list");
    if (list.get() == nullptr) {
        return;
    }
    auto const index = list->selected_index();
    if (index == -1) {
        return;
    }
    if (static_cast<std::int32_t>(list->items.size()) < static_cast<std::int32_t>(MINIMUM_LAYER_COUNT_FOR_REMOVAL)) {
        return;
    }
    auto const position_index = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT(environment.background_layers.size() > position_index);
    environment.background_layers.erase(environment.background_layers.begin() + static_cast<std::ptrdiff_t>(position_index));
    auto const new_count = static_cast<std::uint32_t>(environment.background_layers.size());
    update_background_layer_list(index - (static_cast<std::uint32_t>(index) == new_count ? 1 : 0));
    mark_modified();
}

void EnvironmentEditorDialog::edit_background_layer() {
    auto const list = find_list_view("genbolayers.list");
    if (list.get() == nullptr) {
        return;
    }
    auto const index = list->selected_index();
    if (index < 0 || !(environment.background_layers.size() > static_cast<std::uint32_t>(index))) {
        return;
    }
    auto* const created = new EnvironmentBackgroundLayerDialog("Environment Base", directory);
    engine::IntrusivePointer<engine::RefObject> const holder{created};
    auto& source = environment.background_layers[static_cast<std::uint32_t>(index)];
    created->layer.texture.assign(source.texture);
    created->layer.plant_mask.assign(source.plant_mask);
    created->layer.copy_values(source);
    if (created->run_modal() == engine::gui::DialogResult::accepted) {
        auto& target = environment.background_layers[static_cast<std::uint32_t>(index)];
        target.texture.assign(created->layer.texture);
        target.plant_mask.assign(created->layer.plant_mask);
        target.copy_values(created->layer);
        mark_modified();
    }
}

void EnvironmentEditorDialog::generate_rivers() {
    if (!transfer_data(true, nullptr)) {
        return;
    }
    auto* const created = new EnvironmentRiverGeneratorDialog(&environment);
    engine::IntrusivePointer<engine::RefObject> const holder{created};
    if (created->run_modal() == engine::gui::DialogResult::accepted) {
        mark_modified();
    }
}

namespace {
constexpr std::size_t CLOUD_NAME_SIZE = 0x64;

constexpr std::size_t BACKGROUND_PLANT_NAME_SIZE = 0x100;

constexpr double MINIMUM_LATITUDE = -90.0;

constexpr double MAXIMUM_LATITUDE = 90.0;

constexpr double MAXIMUM_LONGITUDE = 360.0;
}

void EnvironmentEditorDialog::exchange_validated_path(engine::gui::DataExchange* exchange, char const* field_name, engine::FilePath& value) {
    auto const flags = engine::gui::PathFieldFlag::validated;
    exchange->path(field_name, directory, &value, flags);
}

void EnvironmentEditorDialog::exchange_cloud_layer(engine::gui::DataExchange* exchange, std::int32_t layer, EnvironmentCloudLayer& cloud) {
    std::array<char, CLOUD_NAME_SIZE> name;
    std::snprintf(name.data(), name.size(), "cloudlayer%dtexture.textfield", layer);
    exchange_validated_path(exchange, name.data(), cloud.texture);
    std::snprintf(name.data(), name.size(), "cloudlayer%dscale.textfield", layer);
    exchange->float_value(name.data(), &cloud.scale);
    std::snprintf(name.data(), name.size(), "cloudlayer%dscroll.textfield", layer);
    exchange->float_value(name.data(), &cloud.scroll);
}

void EnvironmentEditorDialog::exchange_background_plant(engine::gui::DataExchange* exchange, std::int32_t plant_number, EnvironmentBackgroundPlant& plant) {
    std::array<char, BACKGROUND_PLANT_NAME_SIZE> name;
    std::snprintf(name.data(), name.size(), "bgtree%d.textfield", plant_number);
    exchange_validated_path(exchange, name.data(), plant.path);
    std::snprintf(name.data(), name.size(), "bgtree%d.slider", plant_number);
    exchange->float_value(name.data(), &plant.intensity);
}

void EnvironmentEditorDialog::exchange_data(engine::gui::DataExchange* exchange) {
    exchange->path("path.textfield", &file_path);
    exchange->string("description.textfield", &environment.description, true);
    exchange_validated_path(exchange, "preview.textfield", environment.preview_path);
    exchange_validated_path(exchange, "skyboxup.textfield", environment.skybox_up);
    exchange_validated_path(exchange, "skyboxdown.textfield", environment.skybox_down);
    exchange_validated_path(exchange, "skyboxnorth.textfield", environment.skybox_north);
    exchange_validated_path(exchange, "skyboxsouth.textfield", environment.skybox_south);
    exchange_validated_path(exchange, "skyboxwest.textfield", environment.skybox_west);
    exchange_validated_path(exchange, "skyboxeast.textfield", environment.skybox_east);
    exchange->check_box("skyboxupperhalf.checkbox", &environment.skybox_upper_half);
    exchange->check_box("skyboxcompatmode.checkbox", &environment.skybox_up_down_rotated);
    exchange->check_box("dynamicsky.checkbox", &environment.dynamic_sky);
    exchange->float_value("dynskylatitude.textfield", &environment.latitude);
    exchange->validate_number_range_effect("dynskylatitude.textfield", MINIMUM_LATITUDE, MAXIMUM_LATITUDE);
    exchange->float_value("dynskylongitude.textfield", &environment.longitude);
    exchange->validate_number_range_effect("dynskylongitude.textfield", -360.0, MAXIMUM_LONGITUDE);
    exchange->byte("dynskyhours.textfield", &environment.hours);
    exchange->validate_integer_range_effect("dynskyhours.textfield", 0, 23, false);
    exchange->byte("dynskyminutes.textfield", &environment.minutes);
    exchange->validate_integer_range_effect("dynskyminutes.textfield", 0, 59, false);
    exchange->byte("dynskymonth.textfield", &environment.month);
    exchange->validate_integer_range_effect("dynskymonth.textfield", 1, 12, false);
    exchange->byte("dynskyday.textfield", &environment.day);
    exchange->validate_integer_range_effect("dynskyday.textfield", 1, 31, false);
    exchange->check_box("dynskyupperhalf.checkbox", &environment.dynamic_sky_upper_half);
    exchange->float_value("dynskyovercast.textfield", &environment.overcast_intensity);
    exchange->validate_number_range_effect("dynskyovercast.textfield", 0.0, 1.0);
    exchange->check_box("rendersun.checkbox", &environment.sun_render);
    exchange->float_value("sunazimuth.textfield", &environment.sun_azimuth);
    exchange->validate_number_range_effect("sunazimuth.textfield", 0.0, MAXIMUM_LONGITUDE);
    exchange->float_value("sunelevation.textfield", &environment.sun_elevation);
    exchange->validate_number_range_effect("sunelevation.textfield", MINIMUM_LATITUDE, MAXIMUM_LATITUDE);
    exchange->color("sundiffuse.colorfield", &environment.sun_diffuse_color);
    exchange->color("sunambient.colorfield", &environment.sun_ambient_color);
    exchange->check_box("enablemoon.checkbox", &environment.moon_render);
    exchange->float_value("moonazimuth.textfield", &environment.moon_azimuth);
    exchange->validate_number_range_effect("moonazimuth.textfield", 0.0, MAXIMUM_LONGITUDE);
    exchange->float_value("moonelevation.textfield", &environment.moon_elevation);
    exchange->validate_number_range_effect("moonelevation.textfield", MINIMUM_LATITUDE, MAXIMUM_LATITUDE);
    exchange->float_value("moonstate.textfield", &environment.moon_state);
    exchange->validate_number_range_effect("moonstate.textfield", 0.0, 1.0);
    exchange->float_value("moonrotation.textfield", &environment.moon_rotation);
    exchange->validate_number_range_effect("moonrotation.textfield", 0.0, MAXIMUM_LONGITUDE);
    exchange->float_value("moonintensity.textfield", &environment.moon_intensity);
    exchange->validate_number_range_effect("moonintensity.textfield", 0.0, 1.0);
    exchange->float_value("windazimuth.textfield", &environment.wind_azimuth);
    exchange->validate_number_range_effect("windazimuth.textfield", 0.0, 360.0);
    auto const maximum_wind_speed = wind_speed_from_beaufort(12.0);
    exchange->float_value("windspeed.textfield", &environment.wind_speed);
    exchange->validate_number_range_effect("windspeed.textfield", 0.0, maximum_wind_speed);
    exchange->float_value("fogdensity.textfield", &environment.fog_density);
    exchange->validate_number_range_effect("fogdensity.textfield", 0.0, static_cast<double>(0.05f));
    exchange->color("fog.colorfield", &environment.fog_color);
    exchange->float_value("rainintensity.textfield", &environment.rain_intensity);
    exchange->validate_number_range_effect("rainintensity.textfield", 0.0, 1.0);
    exchange->float_value("snowintensity.textfield", &environment.snow_intensity);
    exchange->validate_number_range_effect("snowintensity.textfield", 0.0, 1.0);
    exchange->check_box("dynamicclouds.checkbox", &environment.dynamic_clouds);
    exchange->float_value("dyncloudcoverage.textfield", &environment.dynamic_cloud_coverage);
    exchange->validate_number_range_effect("dyncloudcoverage.textfield", 0.0, 1.0);
    exchange->float_value("thunderintensity.textfield", &environment.thunder_intensity);
    exchange->validate_number_range_effect("thunderintensity.textfield", 0.0, 1.0);
    exchange_cloud_layer(exchange, 1, environment.cloud_layers[0]);
    exchange_cloud_layer(exchange, 2, environment.cloud_layers[1]);
    exchange->check_box("generatedbackground.checkbox", &environment.generated_background);
    exchange->set_label_text("genbominheightunit.label", unit_system().get()->length_unit_name());
    exchange->set_label_text("genbomaxheightunit.label", unit_system().get()->length_unit_name());
    exchange->converted_float("genbominheight.textfield", &environment.background_min_height,
                              unit_system().get()->distance_converter());
    exchange->converted_float("genbomaxheight.textfield", &environment.background_max_height,
                              unit_system().get()->distance_converter());
    exchange->set_label_text("genboperlinsizeunit.label", unit_system().get()->length_unit_name());
    exchange->converted_float("genboperlinsize.textfield", &environment.background_perlin_size,
                              unit_system().get()->distance_converter());
    exchange->float_value("innerfadeslope.textfield", &environment.background_inner_fade_slope);
    exchange->float_value("outerfadeslope.textfield", &environment.background_outer_fade_slope);
    exchange->float_value("genbopersistence.textfield", &environment.background_perlin_persistence);
    exchange->validate_number_range_effect("genbopersistence.textfield", 0.0, 1.0);
    exchange->set_label_text("genboperlinoffsetxunit.label", unit_system().get()->length_unit_name());
    exchange->converted_float("genboperlinoffsetx.textfield", &environment.background_perlin_offset_x,
                              unit_system().get()->distance_converter());
    exchange->set_label_text("genboperlinoffsetzunit.label", unit_system().get()->length_unit_name());
    exchange->converted_float("genboperlinoffsetz.textfield", &environment.background_perlin_offset_z,
                              unit_system().get()->distance_converter());
    exchange_background_plant(exchange, 1, environment.background_plants[0]);
    exchange_background_plant(exchange, 2, environment.background_plants[1]);
    exchange_background_plant(exchange, 3, environment.background_plants[2]);
    exchange->set_label_text("objectdistanceunit.label", unit_system().get()->length_unit_name());
    exchange->set_label_text("objectheightunit.label", unit_system().get()->length_unit_name());
}
}
