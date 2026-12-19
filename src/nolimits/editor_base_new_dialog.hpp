#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_dialog.hpp"

#include <cstdint>
#include <string>

namespace nolimits {
struct EditorBaseNewDialog : engine::gui::Dialog {
    explicit EditorBaseNewDialog(engine::FilePath const& layout_path);

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;
    bool handle_pressed(engine::gui::GUIObject* source) override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;
    virtual char const* title() const = 0;
    virtual char const* question() const = 0;

    std::string park_name;
    engine::FilePath park_path;
    bool updating_controls = false;
    bool name_appended = false;

    void update_park_path_text();
    void park_file_path(engine::FilePath* path) const;
};
}
