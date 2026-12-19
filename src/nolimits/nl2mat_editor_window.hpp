#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/job_state.hpp"
#include "engine/shader_program.hpp"
#include "nolimits/enum_choices.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
struct MultiBrowserDialog;

enum class ShaderMode {
    standard,
    custom,
};

struct NL2MATEditorWindow : engine::gui::Dialog {
    NL2MATEditorWindow();

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;
    bool handle_pressed(engine::gui::GUIObject* source) override;
    void help_requested() override;
    bool handle_window_event(engine::gui::Window* source, engine::gui::WindowEvent type, std::int32_t argument, engine::gui::Variant const* first,
                             engine::gui::Variant const* second) override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;

    std::shared_ptr<engine::ShaderProgram> program;
    std::int32_t transparency_mode_index;
    bool polygon_offset;
    bool no_depth_write;
    bool pbr_workflow;
    bool true_pbr_mode;
    std::int32_t blend_source_index;
    std::int32_t blend_destination_index;
    std::int32_t depth_function_index;
    std::int32_t shader_mode_index;
    bool override_diffuse;
    bool override_specular;
    bool override_shininess;
    bool linear_shading;
    std::uint32_t diffuse_color;
    std::uint32_t specular_color;
    std::uint32_t pbr_diffuse_color;
    std::int32_t color_source_index;
    std::uint32_t constant_color;
    std::int32_t alpha_source_index;
    float constant_alpha;
    float alpha_depth_factor;
    float alpha_depth_offset;
    bool reflections;
    bool bump_reflections;
    bool reflect_affected_by_specular;
    bool z_feather;
    bool z_feather_scale;
    float z_feather_fade_distance;
    std::vector<engine::FilePath> reflection_cube_map_files;
    EnumChoices<engine::CompareFunction> depth_function_choices;
    EnumChoices<engine::ColorSource> color_source_choices;
    EnumChoices<engine::AlphaSource> alpha_source_choices;
    EnumChoices<engine::TransparencyMode> transparency_mode_choices;
    EnumChoices<ShaderMode> shader_mode_choices;
    EnumChoices<engine::BlendFactor> blend_factor_choices;
    bool file_open;
    bool modified;
    bool updating_controls;
    bool experimental_features;

    void open_file(engine::FilePath const* path);
    void load(engine::JobState* job, engine::FilePath const* path);
    void close_file();
    void create_new();
    void open_browser();
    void save();
    void save_as();
    void browse_preview();
    void browse_footstep_sounds();
    void browse_fallback();
    void browse_reflection_cube_map();
    void add_deform_vertices();
    void remove_deform_vertices();
    void edit_deform_vertices();
    void edit_tex_unit(std::int32_t index);
    void update_title();
    void update_enabled_controls();
    void update_shader_controls();
    void update_shader_status();
    void update_roughness_label(double value) const;
    void update_metallic_label(double value) const;
    void update_glossiness_label(double slider_value);
    void reload_controls();
    void read_program(engine::ShaderProgram const* source);
    void write_program();
    bool validate_program(engine::JobState* job) const;
    void reflections_toggled(bool enabled);
    void z_feather_toggled(bool enabled);
    void alpha_source_changed(std::int32_t index);
    void shader_mode_changed(std::int32_t index);
    void transparency_mode_changed(std::int32_t index);
    void mark_modified();

private:
    static void exchange_option(engine::gui::DataExchange* exchange, char const* name, std::uint32_t& options, std::uint32_t bit);
    static void exchange_option(engine::gui::DataExchange* exchange, char const* name, engine::ShaderProgramOption& options, engine::ShaderProgramOption flag);
    static void set_color_fractions(std::uint32_t& destination, float red, float green, float blue);
    static float red_fraction(std::uint32_t color);
    static float green_fraction(std::uint32_t color);
    static float blue_fraction(std::uint32_t color);
    static std::int32_t rounded_percent_double(double fraction);
    void set_percent_label(char const* name, std::int32_t percent);
    template <typename Value>
    void fill_combo(char const* name, EnumChoices<Value> const& choices);
};

MultiBrowserDialog* open_park_material_browser();

}
