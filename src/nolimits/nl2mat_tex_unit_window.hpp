#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/shader_program.hpp"
#include "nolimits/enum_choices.hpp"

#include <cstdint>
#include <initializer_list>
#include <vector>

namespace nolimits {
struct NL2MATTexUnitWindow : engine::gui::Dialog {
    NL2MATTexUnitWindow(engine::FilePath const* base_path, std::int32_t index, bool pbr_workflow);

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;
    void help_requested() override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;
    bool confirm_close(engine::gui::DialogResult reason) override;

    engine::TexUnit unit;
    engine::FilePath const* base;
    engine::FilePath path;
    std::vector<engine::FilePath> cube_map_files;
    std::vector<engine::FilePath> animation_files;
    float animation_frequency;
    std::uint32_t color;
    std::int32_t source_index;
    std::int32_t entity_key;
    std::int32_t bump_mode_index;
    std::int32_t unit_index;
    std::int32_t tc_gen_index;
    bool clamps;
    bool updating_tc_mod_controls;
    bool supports_parallax = false;
    EnumChoices<engine::BumpMode> bump_mode_choices;
    EnumChoices<engine::TcGen> tc_gen_choices;
    EnumChoices<engine::TexUnitSource> source_choices;
    EnumChoices<engine::TextureColorSpace> internal_format_choices;

    void update_source_controls();
    void update_bump_controls();
    void update_tc_gen_controls(bool reset_values);
    void update_tc_mod_controls();
    void browse_map();
    void browse_animation_files();
    void browse_cube_map_files();
    void edit_tc_mod_stage(std::int32_t index);

private:
    void clear_numeric_for_all(std::initializer_list<char const*> names);
    static void exchange_texture_option(engine::gui::DataExchange* exchange, char const* name, std::uint16_t* flags, std::uint32_t bit);
};
}
