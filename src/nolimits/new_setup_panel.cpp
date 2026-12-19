#include "nolimits/new_setup_panel.hpp"

#include "engine/file_path.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/settings.hpp"

#include <algorithm>
#include <cstdint>

namespace nolimits {
NewSetupPanel::NewSetupPanel() {
    engine::FilePath const layout_path("base:data/gui/main/newsetupwindow.xml");
    load_path(layout_path, false);
}

engine::IntrusivePointer<NewSetupPanel>& NewSetupPanel::instance_owner() {
    static engine::IntrusivePointer<NewSetupPanel> panel;
    return panel;
}

NewSetupPanel* NewSetupPanel::instance() {
    auto& owner = instance_owner();
    if (owner == nullptr) {
        owner.reset(new NewSetupPanel());
    }
    return owner.get();
}

void NewSetupPanel::release_instance() {
    auto& owner = instance_owner();
    if (owner == nullptr) {
        return;
    }
    owner->hide();
    owner.reset(nullptr);
}

void NewSetupPanel::refresh_volumes() {
    auto const* current = settings();
    if (current == nullptr) {
        return;
    }
    auto const saved_updating_controls = updating_controls;
    updating_controls = true;
    set_view_numeric("soundvol.slider", static_cast<double>(static_cast<float>(current->sound_volume) / 65535.0f));
    set_view_numeric("musicvol.slider", static_cast<double>(static_cast<float>(current->music_volume) / 65535.0f));
    updating_controls = saved_updating_controls;
}

bool NewSetupPanel::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (updating_controls) {
        return false;
    }
    auto* const current = mutable_settings();
    if (current == nullptr || static_cast<engine::gui::ViewEvent>(data->type) != engine::gui::ViewEvent::numeric_value_changed) {
        return false;
    }
    std::uint16_t* volume = nullptr;
    if (source->has_identifier("soundvol.slider")) {
        volume = &current->sound_volume;
    } else if (source->has_identifier("musicvol.slider")) {
        volume = &current->music_volume;
    } else {
        return false;
    }
    auto const fraction = static_cast<float>(engine::gui::object_event_number(data));
    *volume = static_cast<std::uint16_t>(std::clamp(engine::round_to_integer(engine::clamped(fraction, 0.0f, 1.0f) * 65535.0f), 0, 0xffff));
    Main::apply_sound_settings();
    return true;
}
}
