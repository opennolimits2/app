#include "nolimits/nl2sco_light_dialog.hpp"

#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui_message_dialog.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_pop_up_menu.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/pop_up_menu.hpp"
#include "engine/gui/pop_up_menu_callback.hpp"
#include "engine/job_messages.hpp"
#include "engine/light.hpp"
#include "engine/model.hpp"
#include "engine/node.hpp"
#include "engine/node_owner.hpp"
#include "engine/gui/bitmap_preview_loader.hpp"
#include "nolimits/chosen_files.hpp"
#include "nolimits/editor_import_coaster.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/unit_system_calls.hpp"
#include "nolimits/version.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <new>
#include <string>
#include <vector>

namespace nolimits {

namespace {

constexpr auto MESSAGE_BUTTONS = engine::gui::MessageDialogFlag::ok | engine::gui::MessageDialogFlag::info_icon;
constexpr std::int32_t POP_UP_PLACEMENT = 0;
constexpr std::int32_t FROM_MODEL_SETUP = 1;
constexpr std::int32_t spot_type = 1;
}

NL2SCOLightDialog::NL2SCOLightDialog(engine::FilePath const* new_base_path, engine::FilePath const* new_content_path, engine::FilePath const* new_model_path)
    : base_path(new_base_path), content_path(new_content_path), model_path(new_model_path), model_exists(engine::File::path_exists(*model_path)) {
    engine::FilePath const layout_path("base:data/gui/editor/scenery/nl2scolightwindow.xml");
    load_path(layout_path, true);
}

void NL2SCOLightDialog::update_controls() {
    auto setup = find_combo_box_view("setup.combobox");
    if (setup.get() != nullptr) {
        setup->clear_items(false);
        setup->add_item("Custom", false);
        setup->add_item("From 3D Model", false);
        setup->refresh_items();
    }
    auto const type = find_combo_box_view("type.combobox");
    setup = engine::IntrusivePointer<engine::gui::ComboBoxView>();
    if (type.get() != nullptr) {
        type->clear_items(false);
        type->add_item("Point (Omni)", false);
        type->add_item("Spot", false);
        type->refresh_items();
    }
    if (light.from_model != 0) {
        update_from_model();
    }
    Dialog::update_controls();
    update_enabled_controls();
}

void NL2SCOLightDialog::update_from_model() {
    if (!model_exists || light.from_model == 0) {
        return;
    }
    engine::JobState job;
    auto const loaded = load_model(job);
    if (loaded.get() == nullptr) {
        return;
    }
    auto* const model = loaded.get();
    auto const count = static_cast<std::int32_t>(model->node_count());
    for (std::int32_t index = 0; index < count; ++index) {
        auto const* const node = model->node_at(index);
        if (node == nullptr || node->light == nullptr || node->name != light.name) {
            continue;
        }
        auto const* const model_light = node->light.get();
        light.is_spot = model_light->type == engine::LightType::spot;
        light.position.x = model_light->position.x;
        light.position.y = model_light->position.y;
        light.position.z = model_light->position.z;
        light.direction = model_light->direction;
        light.up_vector = model_light->up;
        if (node->parent != nullptr && node->parent->owner != nullptr) {
            light.parent = node->parent->name;
        } else {
            light.parent.clear();
        }
        return;
    }
    engine::add_job_warning_formatted(job, "No light with name='%s' found within model file", light.name.c_str());
}

void NL2SCOLightDialog::update_enabled_controls() {
    auto* const window = this;
    auto checked = false;
    std::int32_t value = 0;
    window->get_view_integer("type.combobox", &value);
    auto const type = value;
    value = 0;
    window->get_view_integer("setup.combobox", &value);
    auto const setup = value;
    window->set_view_enabled("browsename.button", setup == FROM_MODEL_SETUP && model_exists);
    auto const custom = setup != FROM_MODEL_SETUP;
    window->set_view_enabled("name.textfield", custom);
    window->set_view_enabled("type.combobox", custom);
    window->set_view_enabled("parent.textfield", custom);
    window->set_view_enabled("browseparent.button", setup != FROM_MODEL_SETUP && model_exists);
    auto const spot = type == spot_type;
    window->set_view_enabled("posx.textfield", custom);
    window->set_view_enabled("posy.textfield", custom);
    window->set_view_enabled("posz.textfield", custom);
    window->set_view_enabled("cutoff.textfield", spot);
    window->set_view_enabled("spotexponent.textfield", spot);
    auto const spot_orientation = spot && custom;
    window->set_view_enabled("dirx.textfield", spot_orientation);
    window->set_view_enabled("diry.textfield", spot_orientation);
    window->set_view_enabled("dirz.textfield", spot_orientation);
    window->set_view_enabled("upx.textfield", spot_orientation);
    window->set_view_enabled("upy.textfield", spot_orientation);
    window->set_view_enabled("upz.textfield", spot_orientation);
    window->get_view_boolean("halo.checkbox", &checked);
    window->set_view_enabled("halozoffset.textfield", checked);
    window->set_view_enabled("halosize.textfield", checked);
    window->set_view_enabled("halointensity.textfield", checked);
    if (!checked) {
        window->set_view_numeric("halozoffset.textfield", 0.0);
        window->set_view_numeric("halosize.textfield", unit_system().get()->length_to_unit(1.0));
        window->set_view_numeric("halointensity.textfield", 1.0);
    }
    window->set_view_enabled("volume.checkbox", spot);
    if (!spot) {
        window->set_view_boolean("volume.checkbox", false);
        window->set_view_boolean("spotshadow.checkbox", false);
    }
    window->get_view_boolean("volume.checkbox", &checked);
    auto const volume = checked && spot;
    window->set_view_enabled("volumerange.textfield", volume);
    window->set_view_enabled("volumesize.textfield", volume);
    window->set_view_enabled("volumeintensity.textfield", volume);
    window->set_view_enabled("spotshadow.checkbox", spot);
    window->set_view_enabled("spottexture.textfield", spot);
    window->set_view_enabled("spottexture.button", spot);
    if (!spot) {
        window->set_view_string("spottexture.textfield", "");
    }
    if (checked) {
        return;
    }
    window->set_view_numeric("volumerange.textfield", unit_system().get()->length_to_unit(1.0));
    window->set_view_numeric("volumesize.textfield", 0.0);
}

void NL2SCOLightDialog::exchange_data(engine::gui::DataExchange* exchange) {
    using namespace engine::gui;
    exchange->string("name.textfield", &light.name, true);
    exchange->string("parent.textfield", &light.parent, true);
    exchange->converted_float("posx.textfield", &light.position.x, unit_system().get()->distance_converter());
    exchange->set_label_text("posxunit.label", unit_system().get()->length_unit_name());
    exchange->converted_float("posy.textfield", &light.position.y, unit_system().get()->distance_converter());
    exchange->set_label_text("posyunit.label", unit_system().get()->length_unit_name());
    exchange->converted_float("posz.textfield", &light.position.z, unit_system().get()->distance_converter());
    exchange->set_label_text("poszunit.label", unit_system().get()->length_unit_name());
    exchange->converted_float("range.textfield", &light.range, unit_system().get()->distance_converter());
    exchange->set_label_text("rangeunit.label", unit_system().get()->length_unit_name());
    validate_sign_effect(exchange, "range.textfield", false);
    exchange->color("color.colorfield", &light.color.channels);
    exchange->float_value("intensity.textfield", &light.intensity);
    exchange->check_box("effectsonly.checkbox", &light.effects_only);
    std::int32_t selection = static_cast<std::int8_t>(light.is_spot);
    exchange->integer("type.combobox", &selection);
    light.is_spot = static_cast<std::uint8_t>(selection) != 0;
    selection = light.from_model;
    exchange->integer("setup.combobox", &selection);
    light.from_model = selection != 0;
    exchange->float_value("dirx.textfield", &light.direction.x);
    exchange->float_value("diry.textfield", &light.direction.y);
    exchange->float_value("dirz.textfield", &light.direction.z);
    exchange->float_value("upx.textfield", &light.up_vector.x);
    exchange->float_value("upy.textfield", &light.up_vector.y);
    exchange->float_value("upz.textfield", &light.up_vector.z);
    exchange->float_value("cutoff.textfield", &light.spot_cutoff);
    exchange->validate_number_range_effect("cutoff.textfield", 0.0, 89.0);
    exchange->float_value("spotexponent.textfield", &light.spot_exponent);
    exchange->validate_number_range_effect("spotexponent.textfield", 0.0, 128.0);
    exchange->check_box("halo.checkbox", &light.halo_visible);
    exchange->converted_float("halozoffset.textfield", &light.halo_z_offset, unit_system().get()->distance_converter());
    exchange->set_label_text("halozoffsetunit.label", unit_system().get()->length_unit_name());
    exchange->converted_float("halosize.textfield", &light.halo_size, unit_system().get()->distance_converter());
    exchange->set_label_text("halosizeunit.label", unit_system().get()->length_unit_name());
    exchange->float_value("halointensity.textfield", &light.halo_intensity);
    auto checked = false;
    if (get_view_boolean("halo.checkbox", &checked) && checked) {
        validate_sign_effect(exchange, "halosize.textfield", false);
        exchange->validate_number_range_effect("halointensity.textfield", 0.0, 1.0);
    }
    exchange->validate_number_range_effect("intensity.textfield", 0.001f, 1000.0);
    exchange->check_box("volume.checkbox", &light.has_volume);
    exchange->converted_float("volumerange.textfield", &light.volume_range, unit_system().get()->distance_converter());
    exchange->set_label_text("volumerangeunit.label", unit_system().get()->length_unit_name());
    validate_sign_effect(exchange, "volumerange.textfield", false);
    exchange->converted_float("volumesize.textfield", &light.volume_size, unit_system().get()->distance_converter());
    exchange->set_label_text("volumesizeunit.label", unit_system().get()->length_unit_name());
    exchange->float_value("volumeintensity.textfield", &light.volume_intensity);
    exchange->check_box("spotshadow.checkbox", &light.has_shadow);
    if (get_view_boolean("volume.checkbox", &checked) && checked) {
        validate_sign_effect(exchange, "volumesize.textfield", false);
        exchange->validate_number_range_effect("volumeintensity.textfield", 0.0, 1.0);
    }
    auto const path_flags = engine::gui::PathFieldFlag::validated;
    exchange->path("spottexture.textfield", *base_path, &light.cookie_texture_path, path_flags);
}

bool NL2SCOLightDialog::handle_pressed(engine::gui::GUIObject* source) {
    if (source->has_identifier("browseparent.button")) {
        browse_parent();
        return true;
    }
    if (source->has_identifier("browsename.button")) {
        browse_name();
        return true;
    }
    if (source->has_identifier("spottexture.button")) {
        browse_spot_texture();
        return true;
    }
    return false;
}

void NL2SCOLightDialog::browse_parent() {
    engine::JobState job;
    auto const loaded = load_model(job);
    if (loaded.get() == nullptr) {
        return;
    }
    auto* const model = loaded.get();
    std::vector<std::string> names;
    auto const count = static_cast<std::int32_t>(model->node_count());
    names.reserve(static_cast<std::size_t>(static_cast<std::int64_t>(count)));
    for (std::int32_t index = 0; index < count; ++index) {
        auto const node = model->node_reference(index);
        if (node.get() == nullptr) {
            continue;
        }
        if (node->owner != nullptr && !node->name.empty()) {
            names.push_back(node->name);
        }
    }
    std::sort(names.begin(), names.end());
    if (names.empty()) {
        auto const buttons = MESSAGE_BUTTONS;
        engine::gui::MessageDialog::show_modal(application_name, "The model file has currently no named elements", &buttons);
        return;
    }
    auto menu = engine::gui::create_menu_item_menu();
    menu->add_text_item("<none>");
    for (auto const& name : names) {
        menu->add_text_item(name.c_str());
    }
    engine::gui::PopUpMenu pop_up(menu.get(), nullptr, {.focused = true});
    auto const choice = pop_up.show(POP_UP_PLACEMENT, nullptr);
    if (choice < 0 || names.size() < static_cast<std::uint32_t>(choice)) {
        return;
    }
    auto const* const text = choice == 0 ? "" : names[static_cast<std::uint32_t>(choice) - 1].c_str();
    set_view_string("parent.textfield", text);
}

void NL2SCOLightDialog::browse_name() {
    engine::JobState job;
    auto const loaded = load_model(job);
    if (loaded.get() == nullptr) {
        return;
    }
    auto* const model = loaded.get();
    std::vector<std::string> names;
    auto const count = static_cast<std::int32_t>(model->node_count());
    names.reserve(static_cast<std::size_t>(static_cast<std::int64_t>(count)));
    for (std::int32_t index = 0; index < count; ++index) {
        auto const* const node = model->node_at(index);
        if (node == nullptr || node->light == nullptr || node->name.empty()) {
            continue;
        }
        names.emplace_back();
        names.back().assign(node->name.c_str());
    }
    std::sort(names.begin(), names.end());
    if (names.empty()) {
        auto const buttons = MESSAGE_BUTTONS;
        engine::gui::MessageDialog::show_modal(application_name, "The model file has currently no named lights", &buttons);
        return;
    }
    auto menu = engine::gui::create_menu_item_menu();
    for (auto const& name : names) {
        menu->add_text_item(name.c_str());
    }
    engine::gui::PopUpMenu pop_up(menu.get(), nullptr, {.focused = true});
    auto const choice = pop_up.show(POP_UP_PLACEMENT, nullptr);
    if (choice < 0 || names.size() <= static_cast<std::uint32_t>(choice)) {
        return;
    }
    auto const& chosen = names[static_cast<std::uint32_t>(choice)];
    set_view_string("name.textfield", chosen.c_str());
    light.name = chosen;
    light.from_model = true;
    update_from_model();
    transfer_data(false, nullptr);
}

void NL2SCOLightDialog::browse_spot_texture() {
    ChosenFiles chosen;
    engine::FilePath start;
    if (base_path->is_file_system_path()) {
        get_view_path("spottexture.textfield", *base_path, &start);
        if (start.text.empty()) {
            start.assign(*base_path);
            start.append_component("spottexture.jpg");
        }
    }
    engine::IntrusivePointer<engine::gui::BitmapPreviewLoader> const loader{new engine::gui::BitmapPreviewLoader(true)};
    auto const filter = bitmap_file_filter(false);
    engine::gui::FileDialogFlag const flags{};
    if (choose_existing_files("Select Spot Texture File", nullptr, nullptr, &start, filter, &chosen.files, loader.get(), &flags)) {
        set_view_path("spottexture.textfield", *base_path, chosen.files.front(), false, false);
    }
}

bool NL2SCOLightDialog::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    auto const type = data->type;
    if (type == static_cast<std::uint8_t>(engine::gui::ViewEvent::boolean_value_changed)) {
        if (!source->has_identifier("halo.checkbox") && !source->has_identifier("volume.checkbox")) {
            return false;
        }
    } else if (type == static_cast<std::uint8_t>(engine::gui::ViewEvent::integer_value_changed)) {
        if (!source->has_identifier("type.combobox") && !source->has_identifier("setup.combobox")) {
            return false;
        }
    } else {
        return false;
    }
    update_enabled_controls();
    return true;
}

engine::IntrusivePointer<engine::Model> NL2SCOLightDialog::load_model(engine::JobState& job) const {
    engine::SceneLoadOptions options;
    engine::FilePath directory;
    if (!content_path->text.empty()) {
        directory.assign(*content_path);
    } else {
        model_path->get_directory(directory);
    }
    return engine::load_scene_model(job, *model_path, directory, &options);
}

}
