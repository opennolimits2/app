#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "nolimits/background_generator.hpp"
#include "nolimits/environment.hpp"
#include "nolimits/environment_background_layer.hpp"
#include "nolimits/environment_cloud_layer.hpp"
#include "nolimits/environment_river.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace engine {
struct JobState;
}

namespace engine::gui {
struct DataExchange;
struct GUIObject;
struct ObjectEventData;
}

namespace nolimits {
struct Park;

struct EnvironmentEditorDialog : engine::gui::Dialog {
    EnvironmentEditorDialog();
    ~EnvironmentEditorDialog() override;

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;
    bool handle_pressed(engine::gui::GUIObject* source) override;
    void help_requested() override;
    bool handle_window_event(engine::gui::Window* source, engine::gui::WindowEvent type, std::int32_t argument, engine::gui::Variant const* first,
                             engine::gui::Variant const* second) override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;

    engine::FilePath file_path;
    engine::FilePath directory;
    Environment environment;
    bool updating_object_controls = false;
    bool updating_controls = false;
    bool modified = false;

    void set_modified(bool value);
    void mark_modified();
    bool save();
    void confirm_save_changes();
    void close_file();
    void edit_selected_script();
    void update_control_states();
    void update_object_list(std::int32_t selection);
    void update_object_controls();
    void apply_object_controls();
    void update_background_layer_buttons();
    void update_background_layer_list(std::int32_t selection);
    void update_skybox_labels();
    void draw_fade_function();
    void update_title();
    bool load_environment(engine::JobState& job, engine::FilePath const& path);
    void new_environment();
    void save_environment_as();
    void browse_texture(char const* name);
    void browse_skybox_face(std::int32_t index);
    void browse_background_plant(std::int32_t index);
    void add_object();
    void remove_object();
    void add_background_layer();
    void remove_background_layer();
    void edit_background_layer();
    void generate_rivers();
    void exchange_cloud_layer(engine::gui::DataExchange* exchange, std::int32_t layer, EnvironmentCloudLayer& cloud);
    void exchange_background_plant(engine::gui::DataExchange* exchange, std::int32_t plant_number, EnvironmentBackgroundPlant& plant);

private:
    static bool is_nonempty_local_path(engine::FilePath const& path);
    void exchange_validated_path(engine::gui::DataExchange* exchange, char const* field_name, engine::FilePath& value);
};

}
