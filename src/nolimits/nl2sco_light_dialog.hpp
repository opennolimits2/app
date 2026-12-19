#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/scene_model.hpp"
#include "nolimits/scene_object_light_source.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
struct NL2SCOLightDialog : engine::gui::Dialog {
    NL2SCOLightDialog(engine::FilePath const* new_base_path, engine::FilePath const* new_content_path, engine::FilePath const* new_model_path);

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;
    bool handle_pressed(engine::gui::GUIObject* source) override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;

    SceneObjectLightSource light;
    engine::FilePath const* base_path;
    engine::FilePath const* content_path;
    engine::FilePath const* model_path;
    bool model_exists;

    void update_from_model();
    void update_enabled_controls();
    void browse_parent();
    void browse_name();
    void browse_spot_texture();
    engine::IntrusivePointer<engine::Model> load_model(engine::JobState& job) const;
};

}
