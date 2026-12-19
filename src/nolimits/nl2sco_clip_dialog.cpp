#include "nolimits/nl2sco_clip_dialog.hpp"

#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/gui_message_dialog.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_pop_up_menu.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/pop_up_menu.hpp"
#include "engine/job_state.hpp"
#include "engine/model.hpp"
#include "engine/scene_model.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/string_tools.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/model_object_names.hpp"
#include "nolimits/unit_system_calls.hpp"
#include "nolimits/version.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <string>
#include <vector>

namespace nolimits {

namespace {

struct MeshName {
    std::string name;
    std::string display;
};

struct MeshNameOrder {
    bool operator()(MeshName const& left, MeshName const& right) const {
        return left.display < right.display;
    }
};

}

NL2SCOClipDialog::NL2SCOClipDialog(engine::FilePath const* new_base_path, engine::FilePath const* new_model_path)
    : base_path(new_base_path), model_path(new_model_path), model_exists(engine::File::path_exists(*model_path)) {
    engine::FilePath const layout_path("base:data/gui/editor/scenery/nl2scoclipwindow.xml");
    load_path(layout_path, true);
    std::string text("All ");
    auto const names = model_object_names(model_path);
    text.append(names.plural);
    set_view_text_string("allmeshes.checkbox", &text);
    text.assign(names.singular);
    text.append(" Name:");
    set_view_text_string("meshname.label", &text);
}

bool NL2SCOClipDialog::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (data->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::boolean_value_changed)) {
        return false;
    }
    if (!source->has_identifier("allmeshes.checkbox")) {
        return false;
    }
    auto* const window = this;
    auto const whole_model = data->argument != 0;
    clip.whole_model = whole_model;
    if (!whole_model) {
        window->set_view_enabled("mesh.textfield", true);
    } else {
        window->set_view_string("mesh.textfield", "");
        window->set_view_enabled("mesh.textfield", clip.whole_model == 0);
    }
    window->set_view_enabled("browsemesh.button", clip.whole_model == 0 && model_exists);
    return true;
}

bool NL2SCOClipDialog::handle_pressed(engine::gui::GUIObject* source) {
    auto const pressed = source->has_identifier("browsemesh.button");
    if (pressed) {
        browse();
    }
    return pressed;
}

void NL2SCOClipDialog::exchange_data(engine::gui::DataExchange* exchange) {
    using namespace engine::gui;
    exchange->check_box("allmeshes.checkbox", &clip.whole_model);
    exchange->string("mesh.textfield", &clip.mesh, true);
    if (clip.whole_model == 0) {
        exchange->validate_string_length_effect("mesh.textfield", 1, true);
        if (exchange->direction == DataExchangeDirection::from_controls) {
            engine::trim(clip.mesh);
        }
    }
    exchange->converted_float("distance.textfield", &clip.distance, unit_system().get()->distance_converter());
    exchange->set_label_text("distanceunit.label", unit_system().get()->length_unit_name());
    validate_sign_effect(exchange, "distance.textfield", false);
}

void NL2SCOClipDialog::browse() {
    if (clip.whole_model != 0 || !model_exists) {
        return;
    }
    engine::JobState job;
    engine::SceneLoadOptions options;
    engine::IntrusivePointer<engine::Model> loaded;
    {
        engine::FilePath const directory;
        loaded = engine::load_scene_model(job, *model_path, directory, &options);
    }
    if (loaded.get() == nullptr) {
        return;
    }
    auto* const model = loaded.get();
    std::vector<MeshName> entries;
    auto const count = static_cast<std::int32_t>(model->mesh_count());
    if (count != 0) {
        entries.reserve(static_cast<std::size_t>(static_cast<std::int64_t>(count)));
        for (std::int32_t index = 0; index != count; ++index) {
            auto const mesh = model->mesh_reference(index);
            if (mesh.get() == nullptr || mesh->name.empty()) {
                continue;
            }
            std::string const candidate(mesh->name);
            auto const known = std::find_if(entries.begin(), entries.end(), [&](MeshName const& entry) { return entry.name == candidate; });
            if (known != entries.end()) {
                continue;
            }
            auto& entry = entries.emplace_back();
            entry.name = mesh->name;
            entry.display = entry.name;
            if (model->node_count_of_mesh(mesh.get()) != 1) {
                continue;
            }
            auto const node = model->node_of_mesh(mesh.get());
            if (node.get() == nullptr) {
                continue;
            }
            std::string const node_name(node->name);
            if (!node_name.empty() && node_name != entry.display) {
                entry.display = node_name;
                entry.display.append(" (");
                entry.display.append(entry.name.data(), entry.name.size());
                entry.display.append(")");
            }
        }
    }
    std::sort(entries.begin(), entries.end(), MeshNameOrder{});
    if (entries.empty()) {
        std::string message("The model file has currently no named ");
        message.append(model_object_names(model_path).plural);
        auto const buttons = engine::gui::MessageDialogFlag::ok | engine::gui::MessageDialogFlag::info_icon;
        engine::gui::MessageDialog::show_modal(application_name, message.c_str(), &buttons);
        return;
    }
    auto menu = engine::gui::create_menu_item_menu();
    menu->add_text_item("<none>");
    for (auto const& entry : entries) {
        menu->add_text_item(entry.display.c_str());
    }
    engine::gui::PopUpMenu pop_up(menu.get(), nullptr, {.focused = true});
    auto const choice = pop_up.show(0, nullptr);
    if (choice < 0 || entries.size() < static_cast<std::uint32_t>(choice)) {
        return;
    }
    auto const text = choice == 0 ? std::string() : entries[static_cast<std::uint32_t>(choice) - 1].name;
    set_view_string("mesh.textfield", text.c_str());
}

}
