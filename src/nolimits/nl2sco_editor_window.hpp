#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "nolimits/model_material.hpp"
#include "nolimits/scene_object_clip.hpp"
#include "nolimits/scene_object_data.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine::gui {
struct ListView;
}

namespace nolimits {
struct MultiBrowserDialog;
struct NL2SCOClipDialog;
struct NL2SCOLightDialog;

struct NL2SCOEditorWindow : engine::gui::Dialog {
    NL2SCOEditorWindow();
    ~NL2SCOEditorWindow() override;

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;
    bool handle_pressed(engine::gui::GUIObject* source) override;
    void help_requested() override;
    bool handle_window_event(engine::gui::Window* source, engine::gui::WindowEvent type, std::int32_t argument, engine::gui::Variant const* first,
                             engine::gui::Variant const* second) override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;

    SceneObjectData scene_object;
    engine::FilePath loaded_path;
    engine::FilePath base_path;
    bool file_open = false;
    bool modified = false;
    bool updating_controls = false;
    bool rescan_materials = false;
    bool choosing_file = false;
    bool ignore_modifications = false;
    std::vector<std::string> model_material_names;
    std::vector<ModelMaterial> materials;

    void load(engine::FilePath const& path);
    void open_file();
    void close_file();
    void save();
    void save_as();
    void create_new();
    void browse_model_path();
    void browse_preview();
    void browse_content_path();
    void add_lod();
    void remove_lod();
    void lod_settings();
    void add_clip();
    void remove_clip();
    void clip_settings();
    void add_light();
    void remove_light();
    void light_settings();
    void duplicate_light();
    void remove_material();
    void select_material();
    void edit_material();
    void rebuild_controls();
    void add_user_texture();
    void remove_user_texture();
    void user_texture_settings();
    void add_user_color();
    void remove_user_color();
    void user_color_settings();
    void generate_new_unique_identifier();
    void update_title();
    void edit_material_at(std::int32_t index);
    void apply_clip(SceneObjectClip const& clip, std::int32_t index);
    void scan_model_materials();
    void fill_lod_list();
    void fill_clip_list();
    void fill_light_list();
    void fill_material_list();
    void fill_user_texture_list();
    void fill_user_color_list();
    void edit_script_settings();
    void edit_script_parameter();
    void move_script_parameter(std::int32_t offset);
    bool mark_modified();
    void mark_modified_if_open();
    NL2SCOClipDialog* create_clip_dialog();
    bool handle_selection_changed(engine::gui::GUIObject* source);
    bool handle_item_double_clicked(engine::gui::GUIObject* source, std::int32_t index);
    bool handle_boolean_changed(engine::gui::GUIObject* source, bool checked);
    bool choose_model_path();
    NL2SCOLightDialog* create_light_dialog();

private:
    bool finish_with_rebuild();
    bool clear_and_transfer(float& value, char const* name);
    static bool selection_made(engine::IntrusivePointer<engine::gui::ListView> const& list);
    static void set_flag(std::uint32_t& flags, std::uint32_t bit, bool value);
    static void exchange_flag_bit(engine::gui::DataExchange* exchange, char const* name, std::uint32_t& flags, std::uint32_t bit);
    static void exchange_length(engine::gui::DataExchange* exchange, char const* name, float* value);
    static bool has_local_path(engine::FilePath const& path);
    static MultiBrowserDialog* open_park_scene_object_browser(engine::FilePath const& park);
    static void select_and_layout(engine::gui::ListView& list, std::int32_t selected);
    static std::int32_t keep_selection_below(std::int32_t selected, std::int32_t count);
};

inline void NL2SCOEditorWindow::mark_modified_if_open() {
    if (!ignore_modifications && file_open) {
        modified = true;
        update_title();
    }
}

std::string generate_unique_identifier();

}
