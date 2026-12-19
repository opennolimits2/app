#include "nolimits/nl2mat_editor_window.hpp"

#include "engine/color.hpp"
#include "engine/console.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_message_dialog.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/list_item.hpp"
#include "engine/gui/list_view.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "engine/key_code.hpp"
#include "engine/log_function.hpp"
#include "engine/scalar_math.hpp"
#include "engine/shader_parser.hpp"
#include "engine/gui/bitmap_preview_loader.hpp"
#include "nolimits/editor_import_coaster.hpp"
#include "nolimits/environment_editor_dialog.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/material_browser.hpp"
#include "nolimits/menu_shortcuts.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/nl2mat_deform_vertices_window.hpp"
#include "nolimits/nl2mat_tex_unit_window.hpp"
#include "nolimits/nl2mat_wave_window.hpp"
#include "nolimits/nl2mat_material_program.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/texture_browser.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace nolimits {

namespace {

constexpr auto FLOAT_ONE = 1.0f;

}

NL2MATEditorWindow::NL2MATEditorWindow() {
    transparency_mode_index = 0;
    polygon_offset = false;
    no_depth_write = false;
    pbr_workflow = false;
    true_pbr_mode = false;
    blend_source_index = 0;
    blend_destination_index = 0;
    depth_function_index = 0;
    shader_mode_index = 0;
    override_diffuse = false;
    override_specular = false;
    override_shininess = false;
    linear_shading = true;
    diffuse_color = 0xff000000;
    specular_color = 0xff000000;
    pbr_diffuse_color = 0xffffffff;
    color_source_index = 0;
    constant_color = 0xffffffff;
    alpha_source_index = 0;
    constant_alpha = FLOAT_ONE;
    alpha_depth_factor = 0.0f;
    alpha_depth_offset = FLOAT_ONE;
    reflections = false;
    bump_reflections = false;
    reflect_affected_by_specular = false;
    z_feather = false;
    z_feather_fade_distance = FLOAT_ONE;
    updating_controls = false;
    program = engine::make_shader_program();
    file_open = false;
    modified = false;
    experimental_features = false;
    using engine::AlphaSource;
    using engine::BlendFactor;
    using engine::ColorSource;
    using engine::CompareFunction;
    using engine::TransparencyMode;
    depth_function_choices.add_choice("Less Or Equal (Default)", CompareFunction::less_equal, true);
    depth_function_choices.add_choice("Less", CompareFunction::less, false);
    depth_function_choices.add_choice("Equal", CompareFunction::equal, false);
    depth_function_choices.add_choice("Always (No Depth-Test)", CompareFunction::always, false);
    color_source_choices.add_choice("", ColorSource::constant, true);
    color_source_choices.add_choice("", ColorSource::constant_lighting, false);
    color_source_choices.add_choice("", ColorSource::standard_lighting, false);
    color_source_choices.add_choice("", ColorSource::bump_lighting, false);
    color_source_choices.add_choice("", ColorSource::vertex, false);
    color_source_choices.add_choice("", ColorSource::wave, false);
    color_source_choices.add_choice("", ColorSource::entity, false);
    alpha_source_choices.add_choice("", AlphaSource::constant, true);
    alpha_source_choices.add_choice("", AlphaSource::vertex, false);
    alpha_source_choices.add_choice("", AlphaSource::vertex_red, false);
    alpha_source_choices.add_choice("", AlphaSource::wave, false);
    alpha_source_choices.add_choice("", AlphaSource::depth, false);
    alpha_source_choices.add_choice("", AlphaSource::entity, false);
    transparency_mode_choices.add_choice("Opaque", TransparencyMode::opaque, true);
    transparency_mode_choices.add_choice("Cutout", TransparencyMode::cutout, false);
    transparency_mode_choices.add_choice("Transparent", TransparencyMode::transparency, false);
    transparency_mode_choices.add_choice("Fade", TransparencyMode::fade, false);
    transparency_mode_choices.add_choice("Add", TransparencyMode::add, false);
    transparency_mode_choices.add_choice("Custom", TransparencyMode::custom, false);
    shader_mode_choices.add_choice("Default", ShaderMode::standard, true);
    shader_mode_choices.add_choice("Custom", ShaderMode::custom, false);
    blend_factor_choices.add_choice("0", BlendFactor::zero, true);
    blend_factor_choices.add_choice("1", BlendFactor::one, false);
    blend_factor_choices.add_choice("SrcColor", BlendFactor::source_color, false);
    blend_factor_choices.add_choice("DstColor", BlendFactor::destination_color, false);
    blend_factor_choices.add_choice("SrcAlpha", BlendFactor::source_alpha, false);
    blend_factor_choices.add_choice("1 - SrcColor", BlendFactor::one_minus_source_color, false);
    blend_factor_choices.add_choice("1 - DstColor", BlendFactor::one_minus_destination_color, false);
    blend_factor_choices.add_choice("1 - SrcAlpha", BlendFactor::one_minus_source_alpha, false);
    blend_factor_choices.add_alias(BlendFactor::destination_alpha, BlendFactor::one);
    blend_factor_choices.add_alias(BlendFactor::one_minus_destination_alpha, BlendFactor::zero);
    updating_controls = true;
    engine::FilePath const layout_path("base:data/gui/editor/scenery/nl2mateditorwindow.xml");
    load_path(layout_path, false);
    MenuShortcut{.key = 'n', .modifier = engine::KeyCode::command}.assign_with_hint(*this, "new.button");
    MenuShortcut{.key = 'o', .modifier = engine::KeyCode::command}.assign_with_hint(*this, "open.button");
    MenuShortcut{.key = 's', .modifier = engine::KeyCode::command}.assign_with_hint(*this, "save.button");
    updating_controls = false;
}

void NL2MATEditorWindow::help_requested() {
    HelpBrowser::open_page("pages/nl2mateditor.html");
}

namespace {
constexpr std::size_t LABEL_BUFFER_SIZE = 100;
}

std::int32_t NL2MATEditorWindow::rounded_percent_double(double fraction) {
    return engine::round_to_integer(engine::unit_clamped(fraction) * 100.0);
}

void NL2MATEditorWindow::set_percent_label(char const* name, std::int32_t percent) {
    std::array<char, LABEL_BUFFER_SIZE> text;
    std::snprintf(text.data(), text.size(), "%d%%", percent);
    set_view_text(name, text.data());
}

void NL2MATEditorWindow::update_roughness_label(double value) const {
    const_cast<NL2MATEditorWindow*>(this)->set_percent_label("roughness.label", rounded_percent_double(value));
}

void NL2MATEditorWindow::update_metallic_label(double value) const {
    const_cast<NL2MATEditorWindow*>(this)->set_percent_label("metallic.label", rounded_percent_double(value));
}

void NL2MATEditorWindow::update_shader_status() {
    auto* const window = this;
    engine::ShaderParser parser;
    std::string text;
    engine::JobState job;
    if (!file_open || program == nullptr) {
        return;
    }
    window->get_view_string("shadertext.textfield", &text);
    engine::FilePath path;
    auto const parsed = parser.parse(nullptr, path, text, program->tex_unit_count, pbr_workflow);
    auto level = engine::LogLevel::notice;
    if (parsed) {
        text = "OK";
    } else if (parser.has_error) {
        text = parser.error_message;
        level = engine::LogLevel::error;
    } else {
        text.clear();
        auto const count = parser.warnings.size();
        for (std::size_t index = 0; index < count; ++index) {
            auto const& warning = parser.warnings[index];
            text.append(warning.data(), warning.size());
            if (index < count - 1) {
                text.append("\n");
            }
        }
        level = engine::LogLevel::warning;
    }
    window->set_view_string("shaderstatus.textfield", text.c_str());
    window->set_view_color("shaderstatus.textfield", engine::console_level_color(level, engine::gui::is_dark_skin()));
}

void NL2MATEditorWindow::update_shader_controls() {
    auto* const window = this;
    auto const previous_updating = updating_controls;
    updating_controls = true;
    std::string shader_text;
    if (!file_open || program == nullptr) {
        window->set_view_enabled("shadermode.combobox", false);
        window->set_view_integer("shadermode.combobox", 0);
        window->set_view_enabled("shadertext.textfield", false);
        window->set_view_string("shadertext.textfield", "");
        window->set_view_enabled("shaderstatus.textfield", false);
        window->set_view_string("shaderstatus.textfield", "");
        window->set_view_enabled("linearshading.checkbox", false);
        window->set_view_boolean("linearshading.checkbox", false);
        updating_controls = previous_updating;
        return;
    }
    window->set_view_enabled("shadermode.combobox", true);
    window->set_view_enabled("shadertext.textfield", true);
    window->set_view_enabled("shaderstatus.textfield", true);
    window->set_view_enabled("linearshading.checkbox", true);
    auto const mode = shader_mode_choices.value_at(shader_mode_index);
    bool read_only = true;
    bool clear_text = false;
    if (mode == ShaderMode::standard) {
        clear_text = true;
        if (window->get_view_integer("rgbgen.radiogroup", &color_source_index) &&
            window->get_view_integer("alphagen.radiogroup", &alpha_source_index) &&
            window->get_view_float("constalphagen.textfield", &constant_alpha)) {
            auto const limited = std::fmin(constant_alpha, 1.0f);
            constant_alpha = constant_alpha > 0.0f ? limited : 0.0f;
            program->color_source = color_source_choices.value_at(color_source_index);
            program->alpha_source = alpha_source_choices.value_at(alpha_source_index);
            if (program->alpha_source == engine::AlphaSource::constant) {
                program->set_alpha_parameters(constant_alpha, 0.0f, 0.0f, 0.0f);
            }
            program->generate_default_shader_core(shader_text);
        }
    } else if (mode == ShaderMode::custom) {
        shader_text = program->shader_core;
        read_only = false;
    }
    auto text_field = window->find_text_field_view("shadertext.textfield");
    if (text_field.get() != nullptr) {
        if (clear_text) {
            shader_text.clear();
        }
        text_field->set_string_value_checked(shader_text.c_str());
        text_field->set_read_only(read_only);
    }
    update_shader_status();
    updating_controls = previous_updating;
}

void NL2MATEditorWindow::reload_controls() {
    auto* const window = this;
    auto const previous_updating = updating_controls;
    updating_controls = true;
    if (program != nullptr) {
        read_program(program.get());
        window->set_view_integer("basictype.radiogroup", pbr_workflow ^ 1);
        window->set_view_boolean("overridediffuse.checkbox", override_diffuse);
        window->set_view_boolean("overridespecular.checkbox", override_specular);
        window->set_view_boolean("overrideshininess.checkbox", override_shininess);
        window->set_view_color("diffuse.color", diffuse_color);
        window->set_view_color("specular.color", specular_color);
        window->set_view_color("pbrdiffuse.color", pbr_diffuse_color);
        window->set_view_numeric("glossiness.slider", static_cast<double>(program->shininess));
        auto const glossiness_fraction = program->shininess * 0.0078125f;
        auto const limited_glossiness = std::fmin(glossiness_fraction, 1.0f) * 100.0f;
        auto const scaled_glossiness = glossiness_fraction > 0.0f ? limited_glossiness : 0.0f;
        set_percent_label("glossiness.label",
                          static_cast<std::int32_t>(scaled_glossiness + (!(scaled_glossiness >= 0.0f) ? -0.49999988f : 0.5f)));
        set_percent_label("roughness.label", rounded_percent_double(static_cast<double>(program->roughness)));
        set_percent_label("metallic.label", rounded_percent_double(static_cast<double>(program->metallic)));
    }
    transfer_data(false, nullptr);
    updating_controls = previous_updating;
}

namespace {
constexpr std::size_t TEX_UNIT_NAME_SIZE = 60;

constexpr std::int32_t TEX_UNIT_SLOTS = 4;

constexpr std::int32_t MAXIMUM_DEFORM_VERTICES_STAGES = 3;

constexpr std::uint64_t DEFORM_VERTICES_TYPE_COUNT = 7;

constexpr std::array DEFORM_VERTICES_TYPE_NAMES = {"Wave", "Move", "Autosprite", "Autosprite2", "Experimental", "Rotate", "Plant"};
}

void NL2MATEditorWindow::update_enabled_controls() {
    auto* const window = this;
    auto const modified_before = modified;
    auto const path_empty = program->file_path.text.empty();
    bool remote_path = false;
    if (program->file_path.text.c_str()[0] != '/') {
        remote_path = program->file_path.protocol_separator() != -1;
    }
    auto const open = file_open;
    auto reflections_value = false;
    auto const previous_updating = updating_controls;
    updating_controls = true;
    auto list = window->find_list_view("deformvertices.list");
    std::int32_t selected_stage = -1;
    if (list.get() != nullptr) {
        auto const previous_selection = list->selected_index();
        list->clear_items(false);
        auto const stage_count = static_cast<std::int32_t>(program->deform_vertices_stage_count);
        for (std::int32_t stage = 0; stage < stage_count; ++stage) {
            auto const raw_type = static_cast<std::int64_t>(static_cast<std::int8_t>(program->deform_vertices_stages[static_cast<std::size_t>(stage)].type));
            auto const* name = "Experimental";
            if (static_cast<std::uint64_t>(raw_type) < DEFORM_VERTICES_TYPE_COUNT) {
                name = DEFORM_VERTICES_TYPE_NAMES[static_cast<std::size_t>(raw_type)];
            }
            list->add_text_item(name, false);
        }
        if (previous_selection >= 0 && previous_selection < stage_count) {
            list->set_selected_index(previous_selection, false);
            selected_stage = previous_selection;
        }
        list->layout();
    }
    auto const stage_selected = open && selected_stage != -1;
    window->set_view_enabled("deformverticessetup.button", stage_selected);
    window->set_view_enabled("removedeformvertices.button", stage_selected);
    window->set_view_enabled("adddeformvertices.button", open ? program->deform_vertices_stage_count < MAXIMUM_DEFORM_VERTICES_STAGES : false);
    window->set_view_visible("fallback.label", experimental_features);
    window->set_view_visible("browsefallback.button", experimental_features);
    window->set_view_visible("fallback.textfield", experimental_features);
    window->set_view_visible("truepbrmode.checkbox", experimental_features);
    window->set_view_visible("reflectmaskedbyalphazero.checkbox", false);
    if (experimental_features) {
        window->set_view_enabled("browsefallback.button", open);
        window->set_view_enabled("fallback.textfield", open);
        window->set_view_enabled("depthfunc.combobox", open);
        window->set_view_enabled("truepbrmode.checkbox", open);
    } else {
        window->set_view_string("fallback.textfield", "");
    }
    window->set_view_visible("depthtestfunction.label", experimental_features);
    window->set_view_visible("depthfunc.combobox", experimental_features);
    window->set_view_enabled("path.textfield", open);
    window->set_view_enabled("save.button", open && !(path_empty || remote_path));
    window->set_view_enabled("saveas.button", open);
    window->set_view_enabled("close.button", open);
    window->set_view_enabled("preview.textfield", open);
    window->set_view_enabled("browsepreview.button", open);
    window->set_view_enabled("description.textfield", open);
    window->set_view_enabled("optionnorender.checkbox", open);
    window->set_view_enabled("optionnoeditorrender.checkbox", open);
    window->set_view_enabled("optionshadowcastonly.checkbox", open);
    window->set_view_enabled("optionnoshadowcast.checkbox", open);
    window->set_view_enabled("optionnoshadowreceive.checkbox", open);
    window->set_view_enabled("optionnofog.checkbox", open);
    window->set_view_enabled("optionnonsolid.checkbox", open);
    window->set_view_enabled("optionalphapick.checkbox", open);
    window->set_view_enabled("optiontopviewonly.checkbox", open);
    window->set_view_enabled("optionoccluder.checkbox", open);
    window->set_view_enabled("optionfakewatersort.checkbox", open);
    window->set_view_enabled("footstepsounds.textfield", open);
    window->set_view_enabled("browsefootstepsounds.button", open);
    window->set_view_visible("import.button", false);
    window->set_view_enabled("import.button", false);
    window->set_view_enabled("deformvertices.list", open);
    window->set_view_enabled("nodepthwrite.checkbox", open);
    window->set_view_enabled("polygonoffset.checkbox", open);
    window->set_view_enabled("overridediffuse.checkbox", open);
    window->set_view_enabled("diffuse.color", open);
    window->set_view_enabled("overridespecular.checkbox", open);
    window->set_view_enabled("overrideshininess.checkbox", open);
    window->set_view_enabled("glossiness.slider", open);
    window->set_view_enabled("glossiness.label", open);
    window->set_view_enabled("specular.color", open);
    auto const pbr_view = open ? pbr_workflow : true;
    auto const deprecated_view = !pbr_view;
    window->set_view_visible("deprecatedworkflow.view", deprecated_view);
    window->set_view_visible("pbrworkflow.view", pbr_view);
    window->set_view_integer("basictype.radiogroup", deprecated_view);
    window->set_view_enabled("basictype.radiogroup", open);
    window->set_view_enabled("metallic.slider", open);
    window->set_view_enabled("roughness.slider", open);
    window->set_view_enabled("pbrdiffuse.color", open);
    if (!open) {
        window->set_view_boolean("overridediffuse.checkbox", false);
        window->set_view_boolean("overridespecular.checkbox", false);
        window->set_view_boolean("overrideshininess.checkbox", false);
        window->set_view_numeric("metallic.slider", 0.0);
        window->set_view_numeric("roughness.slider", 1.0);
        window->set_view_color("pbrdiffuse.color", 0xff000000);
    }
    auto checked = false;
    if (window->get_view_boolean("overridediffuse.checkbox", &checked)) {
        window->set_view_enabled("diffuse.color", checked);
        if (!checked) {
            window->set_view_color("diffuse.color", 0xff000000);
        }
    }
    if (window->get_view_boolean("overridespecular.checkbox", &checked)) {
        window->set_view_enabled("specular.color", checked);
        if (!checked) {
            window->set_view_color("specular.color", 0xff000000);
        }
    }
    if (window->get_view_boolean("overrideshininess.checkbox", &checked)) {
        window->set_view_enabled("glossiness.slider", checked);
        window->set_view_enabled("glossiness.label", checked);
        if (!checked) {
            window->set_view_numeric("glossiness.slider", 0.0);
        }
    }
    window->set_view_visible("reflectaffectedbyspecular.checkbox", deprecated_view);
    window->set_view_visible("reflectionstrength.label", deprecated_view);
    window->set_view_visible("fresnelvariable.textfield", deprecated_view);
    window->set_view_visible("fresnelconst.textfield", deprecated_view);
    window->set_view_visible("fresnelvariable.label", deprecated_view);
    window->set_view_visible("fresnelconst.label", deprecated_view);
    window->set_view_visible("linearshading.checkbox", deprecated_view);
    auto transparency_value = engine::TransparencyMode::opaque;
    if (open) {
        std::array<char, TEX_UNIT_NAME_SIZE> name;
        for (std::int32_t slot = 0; slot < TEX_UNIT_SLOTS; ++slot) {
            std::snprintf(name.data(), name.size(), "tex%d.button", static_cast<int>(slot));
            window->set_view_enabled(name.data(), slot < program->tex_unit_count);
            std::snprintf(name.data(), name.size(), "tex%d.checkbox", static_cast<int>(slot));
            window->set_view_enabled(name.data(), slot == program->tex_unit_count || slot + 1 == program->tex_unit_count);
            window->set_view_boolean(name.data(), slot < program->tex_unit_count);
        }
        window->set_view_enabled("reflections.checkbox", true);
        reflections_value = false;
        window->get_view_boolean("reflections.checkbox", &reflections_value);
        window->set_view_enabled("bumpreflections.checkbox", reflections_value);
        window->set_view_enabled("reflectaffectedbyspecular.checkbox", reflections_value);
        window->set_view_enabled("fresnelvariable.textfield", reflections_value);
        window->set_view_enabled("fresnelconst.textfield", reflections_value);
        window->set_view_enabled("fresnelvariable.label", reflections_value);
        window->set_view_enabled("fresnelconst.label", reflections_value);
        window->set_view_enabled("reflectionstrength.label", reflections_value);
        window->set_view_enabled("reflectioncubemap.label", reflections_value);
        window->set_view_enabled("reflectioncubemap.textfield", reflections_value);
        window->set_view_enabled("reflectioncubemap.button", reflections_value);
        auto const reflections_off = !reflections_value;
        if (reflections_off) {
            window->set_view_boolean("bumpreflections.checkbox", false);
            window->set_view_string("reflectioncubemap.textfield", "");
        }
        if (reflections_off || pbr_view) {
            window->set_view_boolean("reflectaffectedbyspecular.checkbox", false);
            window->set_view_numeric("fresnelvariable.textfield", 0.0);
            window->set_view_numeric("fresnelconst.textfield", 0.0);
        }
        window->set_view_enabled("rgbgen.radiogroup", true);
        window->set_view_enabled("alphagen.radiogroup", true);
        std::int32_t index = 0;
        if (window->get_view_integer("rgbgen.radiogroup", &index)) {
            auto const source = color_source_choices.value_at(index);
            window->set_view_enabled("constrgbgen.color", source == engine::ColorSource::constant);
            if (source != engine::ColorSource::constant) {
                window->set_view_color("constrgbgen.color", 0xffffffff);
            }
            window->set_view_enabled("rgbgenwavesetup.button", source == engine::ColorSource::wave);
        }
        if (window->get_view_integer("alphagen.radiogroup", &index)) {
            auto const source = alpha_source_choices.value_at(index);
            window->set_view_enabled("constalphagen.textfield", source == engine::AlphaSource::constant);
            if (source != engine::AlphaSource::constant) {
                window->set_view_numeric("constalphagen.textfield", 1.0);
            }
            window->set_view_enabled("alphagenwavesetup.button", source == engine::AlphaSource::wave);
            window->set_view_enabled("alphagendepthfactor.textfield", source == engine::AlphaSource::depth);
            window->set_view_enabled("alphagendepthoffset.textfield", source == engine::AlphaSource::depth);
            if (source != engine::AlphaSource::depth) {
                window->set_view_numeric("alphagendepthfactor.textfield", 0.0);
                window->set_view_numeric("alphagendepthoffset.textfield", 1.0);
            }
        }
        window->set_view_enabled("transparencymode.combobox", true);
        if (window->get_view_integer("transparencymode.combobox", &index)) {
            transparency_value = transparency_mode_choices.value_at(index);
        }
    } else {
        for (std::int32_t slot = 0; slot < TEX_UNIT_SLOTS; ++slot) {
            std::array<char, TEX_UNIT_NAME_SIZE> name;
            std::snprintf(name.data(), name.size(), "tex%d.button", static_cast<int>(slot));
            window->set_view_enabled(name.data(), false);
            std::snprintf(name.data(), name.size(), "tex%d.checkbox", static_cast<int>(slot));
            window->set_view_enabled(name.data(), false);
            window->set_view_boolean(name.data(), false);
        }
        window->set_view_enabled("reflections.checkbox", false);
        window->set_view_enabled("bumpreflections.checkbox", false);
        window->set_view_enabled("reflectaffectedbyspecular.checkbox", false);
        window->set_view_enabled("reflectmaskedbyalphazero.checkbox", false);
        window->set_view_enabled("fresnelvariable.textfield", false);
        window->set_view_enabled("fresnelconst.textfield", false);
        window->set_view_enabled("reflectioncubemap.textfield", false);
        window->set_view_enabled("reflectioncubemap.button", false);
        window->set_view_integer("rgbgen.radiogroup", -1);
        window->set_view_enabled("rgbgen.radiogroup", false);
        window->set_view_enabled("constrgbgen.color", false);
        window->set_view_enabled("rgbgenwavesetup.button", false);
        window->set_view_color("constrgbgen.color", 0xff000000);
        window->set_view_integer("alphagen.radiogroup", -1);
        window->set_view_enabled("alphagen.radiogroup", false);
        window->set_view_enabled("constalphagen.textfield", false);
        window->set_view_numeric("constalphagen.textfield", 0.0);
        window->set_view_enabled("alphagenwavesetup.button", false);
        window->set_view_enabled("alphagendepthfactor.textfield", false);
        window->set_view_numeric("alphagendepthfactor.textfield", 0.0);
        window->set_view_enabled("alphagendepthoffset.textfield", false);
        window->set_view_numeric("alphagendepthoffset.textfield", 0.0);
        window->set_view_enabled("transparencymode.combobox", false);
        window->set_view_integer("transparencymode.combobox", transparency_mode_choices.index_from_value(engine::TransparencyMode::opaque));
        window->set_view_enabled("blendsrcfactor.combobox", false);
        window->set_view_enabled("blenddstfactor.combobox", false);
        window->set_view_integer("blendsrcfactor.combobox", blend_factor_choices.index_from_value(engine::BlendFactor::one));
        window->set_view_integer("blenddstfactor.combobox", blend_factor_choices.index_from_value(engine::BlendFactor::zero));
    }
    auto const* description = "Rendered without transparency (fastest)";
    bool blend_parameters_visible = false;
    bool alpha_processing_visible = false;
    switch (transparency_value) {
    case engine::TransparencyMode::cutout:
        description = "Rendered with Alpha-Test (Pixels with Alpha < 0.5 are rejected). Faster than other transparency modes.";
        break;
    case engine::TransparencyMode::transparency:
        description = "Standard transparency controlled by alpha-channel. Specular and reflections are not affected. Good for glass or water.";
        break;
    case engine::TransparencyMode::fade:
        description = "Transparency controlled by alpha-channel. Specular and reflections are faded.";
        alpha_processing_visible = true;
        break;
    case engine::TransparencyMode::add:
        description = "Colors are added to background. Good for glowing particles.";
        break;
    case engine::TransparencyMode::custom:
        description = "Custom blending mode. Usefull for very specific special effects.";
        blend_parameters_visible = true;
        alpha_processing_visible = true;
        break;
    default:
        break;
    }
    window->set_view_text("transparencymodedescription.label", description);
    window->set_view_visible("blendparameters.border", blend_parameters_visible);
    window->set_view_visible("alphaprocessing.border", alpha_processing_visible);
    bool z_feather_possible = false;
    auto const custom_blend = open && transparency_value == engine::TransparencyMode::custom;
    if (open && !reflections_value) {
        z_feather_possible = transparency_value > engine::TransparencyMode::add || transparency_value == engine::TransparencyMode::transparency || transparency_value == engine::TransparencyMode::fade;
    }
    if (custom_blend) {
        window->set_view_enabled("blendsrcfactor.combobox", true);
        window->set_view_enabled("blenddstfactor.combobox", true);
        window->set_view_enabled("blendformula.label", true);
        window->set_view_enabled("blendsrcfactor.label", true);
        window->set_view_enabled("blenddstfactor.label", true);
        window->set_view_enabled("premultiplyalpha.checkbox", true);
    } else {
        window->set_view_enabled("blendsrcfactor.combobox", false);
        window->set_view_enabled("blenddstfactor.combobox", false);
        window->set_view_enabled("blendformula.label", false);
        window->set_view_enabled("blendsrcfactor.label", false);
        window->set_view_enabled("blenddstfactor.label", false);
        window->set_view_integer("blendsrcfactor.combobox", blend_factor_choices.index_from_value(engine::BlendFactor::one));
        window->set_view_integer("blenddstfactor.combobox", blend_factor_choices.index_from_value(engine::BlendFactor::zero));
        window->set_view_enabled("premultiplyalpha.checkbox", false);
        window->set_view_boolean("premultiplyalpha.checkbox", false);
    }
    if (z_feather_possible) {
        window->set_view_enabled("zfeather.checkbox", true);
        window->set_view_enabled("zfeatherhint.label", true);
        if (window->get_view_boolean("zfeather.checkbox", &checked)) {
            window->set_view_enabled("zfeatherfadedist.textfield", checked);
            window->set_view_enabled("zfeatherscale.checkbox", checked);
            window->set_view_enabled("zfeatherfadedist.label", checked);
            window->set_view_enabled("zfeatherfadedistunit.label", checked);
        }
    } else {
        window->set_view_enabled("zfeather.checkbox", false);
        window->set_view_enabled("zfeatherfadedist.textfield", false);
        window->set_view_enabled("zfeatherscale.checkbox", false);
        window->set_view_enabled("zfeatherhint.label", false);
        window->set_view_enabled("zfeatherfadedist.label", false);
        window->set_view_enabled("zfeatherfadedistunit.label", false);
        window->set_view_boolean("zfeather.checkbox", false);
        window->set_view_numeric("zfeatherfadedist.textfield", 1.0);
        window->set_view_boolean("zfeatherscale.checkbox", false);
    }
    updating_controls = previous_updating;
    update_shader_controls();
    if (!modified_before || file_open) {
        if (modified != modified_before) {
            modified = modified_before;
            update_title();
        }
    }
    update_title();
}

namespace {
constexpr auto WAVE_HALF = 0.5f;

constexpr auto WAVE_FREQUENCY = 1.0f;
}

void NL2MATEditorWindow::update_glossiness_label(double slider_value) {
    auto const fraction = static_cast<float>(slider_value * 0.0078125);
    auto const limited = std::fmin(fraction, 1.0f) * 100.0f;
    auto const scaled = fraction > 0.0f ? limited : 0.0f;
    auto const percent = static_cast<std::int32_t>(scaled + (!(scaled >= 0.0f) ? -0.49999988f : 0.5f));
    std::array<char, LABEL_BUFFER_SIZE> text;
    std::snprintf(text.data(), text.size(), "%d%%", percent);
    set_view_text("glossiness.label", text.data());
}

void NL2MATEditorWindow::mark_modified() {
    if (file_open && !modified) {
        modified = true;
        update_title();
    }
}

void NL2MATEditorWindow::reflections_toggled(bool enabled) {
    auto* const window = this;
    auto const previous_updating = updating_controls;
    updating_controls = true;
    if (file_open && program != nullptr) {
        window->set_view_numeric("fresnelconst.textfield", 0.0);
        window->set_view_numeric("fresnelvariable.textfield", enabled ? 0.4f : 0.0);
    }
    updating_controls = previous_updating;
    update_enabled_controls();
}

void NL2MATEditorWindow::z_feather_toggled(bool) {
    auto* const window = this;
    auto const previous_updating = updating_controls;
    updating_controls = true;
    if (file_open && program != nullptr) {
        window->set_view_numeric("zfeatherfadedist.textfield", 1.0);
        window->set_view_boolean("zfeatherscale.checkbox", false);
    }
    updating_controls = previous_updating;
    update_enabled_controls();
}

void NL2MATEditorWindow::alpha_source_changed(std::int32_t index) {
    auto const previous_updating = updating_controls;
    updating_controls = true;
    if (file_open && program != nullptr) {
        if (static_cast<std::uint8_t>(alpha_source_choices.value_at(index)) == 1) {
            program->set_alpha_from_wave(engine::WaveFunction::sine, WAVE_HALF, WAVE_HALF, 0.0f, WAVE_FREQUENCY);
        }
    }
    updating_controls = previous_updating;
    update_enabled_controls();
}

void NL2MATEditorWindow::shader_mode_changed(std::int32_t index) {
    if (program == nullptr) {
        return;
    }
    if (shader_mode_index == index) {
        return;
    }
    if (shader_mode_choices.value_at(shader_mode_index) == ShaderMode::custom) {
        get_view_string("shadertext.textfield", &program->shader_core);
    }
    shader_mode_index = index;
    update_shader_controls();
}

void NL2MATEditorWindow::transparency_mode_changed(std::int32_t index) {
    auto* const window = this;
    auto const previous_updating = updating_controls;
    updating_controls = true;
    if (file_open && program != nullptr) {
        if (static_cast<std::uint8_t>(transparency_mode_choices.value_at(index)) <= 1) {
            window->set_view_boolean("zfeather.checkbox", false);
            window->set_view_numeric("zfeatherfadedist.textfield", 1.0);
            window->set_view_boolean("zfeatherscale.checkbox", false);
        }
    }
    updating_controls = previous_updating;
    update_enabled_controls();
}

void NL2MATEditorWindow::remove_deform_vertices() {
    auto list = find_list_view("deformvertices.list");
    if (list.get() == nullptr) {
        return;
    }
    auto const selected = list->selected_index();
    if (selected < 0 || selected >= program->deform_vertices_stage_count) {
        return;
    }
    auto count = static_cast<std::int32_t>(program->deform_vertices_stage_count);
    for (auto index = selected; index + 1 < count; ++index) {
        program->deform_vertices_stages[static_cast<std::size_t>(index)] = program->deform_vertices_stages[static_cast<std::size_t>(index) + 1];
        count = program->deform_vertices_stage_count;
    }
    program->set_deform_vertices_stage_count(count - 1);
    mark_modified();
    update_enabled_controls();
}

void NL2MATEditorWindow::edit_deform_vertices() {
    auto list = find_list_view("deformvertices.list");
    if (list.get() == nullptr) {
        return;
    }
    auto const selected = list->selected_index();
    if (selected < 0 || selected >= program->deform_vertices_stage_count) {
        return;
    }
    engine::IntrusivePointer<NL2MATDeformVerticesWindow> const window{new NL2MATDeformVerticesWindow()};
    window->stage = program->deform_vertices_stages[static_cast<std::size_t>(selected)];
    if (window->run_modal() == engine::gui::DialogResult::accepted) {
        program->deform_vertices_stages[static_cast<std::size_t>(selected)] = window->stage;
        mark_modified();
        update_enabled_controls();
    }
}

void NL2MATEditorWindow::edit_tex_unit(std::int32_t index) {
    if (program == nullptr) {
        return;
    }
    std::string title;
    auto const pbr_metallic = has_flag(program->options, engine::ShaderProgramOption::pbr_metallic_workflow);
    engine::IntrusivePointer<NL2MATTexUnitWindow> const window{new NL2MATTexUnitWindow(&program->directory, index, pbr_metallic)};
    title.assign("Setup Texture Unit ");
    title.append(std::to_string(index));
    window->set_title(title);
    auto& unit = program->tex_units[static_cast<std::size_t>(index)];
    window->unit = unit;
    if (window->run_modal() == engine::gui::DialogResult::accepted) {
        if (window->unit.differs(unit)) {
            mark_modified();
        }
        program->tex_units[static_cast<std::size_t>(index)] = window->unit;
        update_shader_controls();
    }
}

bool NL2MATEditorWindow::handle_pressed(engine::gui::GUIObject* source) {
    if (source->has_identifier("new.button")) {
        create_new();
        return true;
    }
    if (source->has_identifier("open.button")) {
        open_browser();
        return true;
    }
    if (source->has_identifier("save.button")) {
        save();
        return true;
    }
    if (source->has_identifier("saveas.button")) {
        save_as();
        return true;
    }
    if (source->has_identifier("close.button")) {
        close_file();
        return true;
    }
    if (source->has_identifier("browsepreview.button")) {
        browse_preview();
        return true;
    }
    if (source->has_identifier("browsefootstepsounds.button")) {
        browse_footstep_sounds();
        return true;
    }
    if (source->has_identifier("browsefallback.button")) {
        if (experimental_features) {
            browse_fallback();
        }
        return true;
    }
    if (source->has_identifier("adddeformvertices.button")) {
        add_deform_vertices();
        return true;
    }
    if (source->has_identifier("removedeformvertices.button")) {
        remove_deform_vertices();
        return true;
    }
    if (source->has_identifier("deformverticessetup.button")) {
        edit_deform_vertices();
        return true;
    }
    if (source->has_identifier("rgbgenwavesetup.button")) {
        if (program == nullptr) {
            return true;
        }
        engine::IntrusivePointer<NL2MATWaveWindow> wave_window(new NL2MATWaveWindow());
        wave_window->wave_function = program->color_wave_function;
        wave_window->parameters = {program->color_parameters.x, program->color_parameters.y, program->color_parameters.z,
                                          program->color_parameters.w};
        if (wave_window->run_modal() == engine::gui::DialogResult::accepted) {
            program->set_color_from_wave(wave_window->wave_function, wave_window->parameters[0],
                                         wave_window->parameters[1], wave_window->parameters[2], wave_window->parameters[3]);
        }
        return true;
    }
    if (source->has_identifier("alphagenwavesetup.button")) {
        if (program == nullptr) {
            return true;
        }
        engine::IntrusivePointer<NL2MATWaveWindow> wave_window(new NL2MATWaveWindow());
        wave_window->wave_function = program->alpha_wave_function;
        wave_window->parameters = {program->alpha_parameters.x, program->alpha_parameters.y, program->alpha_parameters.z,
                                          program->alpha_parameters.w};
        if (wave_window->run_modal() == engine::gui::DialogResult::accepted) {
            program->set_alpha_from_wave(wave_window->wave_function, wave_window->parameters[0],
                                         wave_window->parameters[1], wave_window->parameters[2], wave_window->parameters[3]);
        }
        return true;
    }
    if (source->has_identifier("tex0.button")) {
        edit_tex_unit(0);
        return true;
    }
    if (source->has_identifier("tex1.button")) {
        edit_tex_unit(1);
        return true;
    }
    if (source->has_identifier("tex2.button")) {
        edit_tex_unit(2);
        return true;
    }
    if (source->has_identifier("tex3.button")) {
        edit_tex_unit(3);
        return true;
    }
    if (source->has_identifier("reflectioncubemap.button")) {
        browse_reflection_cube_map();
        return true;
    }
    return false;
}

bool NL2MATEditorWindow::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    using engine::gui::ViewEvent;
    auto* const window = this;
    if (updating_controls) {
        return false;
    }
    switch (static_cast<ViewEvent>(data->type)) {
    case ViewEvent::boolean_value_changed:
        mark_modified();
        if (source->has_identifier("overridediffuse.checkbox") || source->has_identifier("overridespecular.checkbox") ||
            source->has_identifier("overrideshininess.checkbox")) {
            update_enabled_controls();
            return true;
        }
        if (source->has_identifier("tex0.checkbox") || source->has_identifier("tex1.checkbox") || source->has_identifier("tex2.checkbox") ||
            source->has_identifier("tex3.checkbox")) {
            if (program == nullptr) {
                return true;
            }
            if (data->argument != 0) {
                program->increment_tex_unit_count();
            } else {
                program->decrement_tex_unit_count();
            }
            update_enabled_controls();
            return true;
        }
        if (source->has_identifier("reflections.checkbox")) {
            reflections_toggled(data->argument != 0);
            return true;
        }
        if (source->has_identifier("zfeather.checkbox")) {
            z_feather_toggled(false);
            return true;
        }
        return false;
    case ViewEvent::integer_value_changed:
        mark_modified();
        if (source->has_identifier("rgbgen.radiogroup")) {
            auto const index = data->argument;
            auto const previous_updating = updating_controls;
            updating_controls = true;
            if (file_open && program != nullptr) {
                if (static_cast<std::uint8_t>(color_source_choices.value_at(index)) == 4) {
                    program->set_color_from_wave(engine::WaveFunction::sine, WAVE_HALF, WAVE_HALF, 0.0f, WAVE_FREQUENCY);
                }
            }
            updating_controls = previous_updating;
            update_enabled_controls();
            return true;
        }
        if (source->has_identifier("alphagen.radiogroup")) {
            alpha_source_changed(data->argument);
            return true;
        }
        if (source->has_identifier("shadermode.combobox")) {
            shader_mode_changed(data->argument);
            return true;
        }
        if (source->has_identifier("transparencymode.combobox")) {
            transparency_mode_changed(data->argument);
            return true;
        }
        if (source->has_identifier("basictype.radiogroup")) {
            if (file_open && program != nullptr) {
                pbr_workflow = data->argument != 1;
            }
            update_enabled_controls();
            return true;
        }
        return false;
    case ViewEvent::numeric_value_changed:
        mark_modified();
        if (source->has_identifier("glossiness.slider")) {
            update_glossiness_label(engine::gui::object_event_number(data));
            return true;
        }
        if (source->has_identifier("metallic.slider")) {
            update_metallic_label(engine::gui::object_event_number(data));
            return true;
        }
        if (source->has_identifier("roughness.slider")) {
            update_roughness_label(engine::gui::object_event_number(data));
            return true;
        }
        return false;
    case ViewEvent::string_value_changed:
        mark_modified();
        if (!source->has_identifier("shadertext.textfield")) {
            return false;
        }
        if (program == nullptr) {
            return true;
        }
        if (shader_mode_choices.value_at(shader_mode_index) == ShaderMode::custom) {
            std::string text;
            if (window->get_view_string("shadertext.textfield", &text)) {
                program->shader_core = text;
            }
        }
        update_shader_status();
        return true;
    case ViewEvent::selection_changed:
        if (source->has_identifier("deformvertices.list")) {
            update_enabled_controls();
            return true;
        }
        return false;
    case ViewEvent::item_double_clicked:
        if (source->has_identifier("deformvertices.list")) {
            edit_deform_vertices();
            return true;
        }
        return false;
    default:
        return false;
    }
}

bool NL2MATEditorWindow::handle_window_event(engine::gui::Window* source, engine::gui::WindowEvent type, std::int32_t argument,
                                             engine::gui::Variant const* first, engine::gui::Variant const* second) {
    if (type == engine::gui::WindowEvent::close_requested) {
        close_file();
    }
    auto const first_copy = *first;
    auto const second_copy = *second;
    return Dialog::handle_window_event(source, type, argument, &first_copy, &second_copy);
}

namespace {
constexpr std::int32_t FOOTSTEP_SOUND_COUNT = 4;

constexpr std::int32_t CUBE_MAP_MINIMUM = 1;

constexpr std::int32_t CUBE_MAP_MAXIMUM = 6;

constexpr std::uint32_t TRUE_PBR_MODE_BIT = 1u << 6;

constexpr auto CHANNEL_MAXIMUM = 255.0f;

constexpr auto MAXIMUM_CUBE_MAP_FACES = 6;
}

void NL2MATEditorWindow::exchange_option(engine::gui::DataExchange* exchange, char const* name, std::uint32_t& options, std::uint32_t bit) {
    auto const before = (options & bit) != 0;
    auto value = before;
    exchange->check_box(name, &value);
    if (value != before) {
        options = (options & ~bit) | (value ? bit : 0u);
    }
}

void NL2MATEditorWindow::exchange_option(engine::gui::DataExchange* exchange, char const* name, engine::ShaderProgramOption& options,
                                         engine::ShaderProgramOption flag) {
    auto const before = has_flag(options, flag);
    auto value = before;
    exchange->check_box(name, &value);
    if (value != before) {
        options = with_flag(options, flag, value);
    }
}

void NL2MATEditorWindow::set_color_fractions(std::uint32_t& destination, float red, float green, float blue) {
    engine::PackedColor color = {.channels = destination};
    color.set_red_fraction(red);
    color.set_green_fraction(green);
    color.set_blue_fraction(blue);
    color.set_alpha(0xff);
    destination = color.channels;
}

float NL2MATEditorWindow::red_fraction(std::uint32_t color) {
    return static_cast<float>(color & 0xff) / CHANNEL_MAXIMUM;
}

float NL2MATEditorWindow::green_fraction(std::uint32_t color) {
    return static_cast<float>((color >> 8) & 0xff) / CHANNEL_MAXIMUM;
}

float NL2MATEditorWindow::blue_fraction(std::uint32_t color) {
    return static_cast<float>((color >> 16) & 0xff) / CHANNEL_MAXIMUM;
}

void NL2MATEditorWindow::exchange_data(engine::gui::DataExchange* exchange) {
    using namespace engine::gui;
    engine::FilePath path;
    if (program == nullptr) {
        return;
    }
    if (exchange->direction == DataExchangeDirection::to_controls) {
        path.assign(program->file_path);
        exchange->path("path.textfield", &path);
    } else if (exchange->direction == DataExchangeDirection::from_controls) {
        std::int32_t basic_type = 0;
        exchange->integer("basictype.radiogroup", &basic_type);
        pbr_workflow = basic_type != 1;
    }
    auto const preview_flags = engine::gui::PathFieldFlag::validated;
    exchange->path("preview.textfield", program->directory, &program->preview, preview_flags);
    if (experimental_features) {
        auto const fallback_flags = engine::gui::PathFieldFlag::validated;
        exchange->path("fallback.textfield", program->directory, &program->fallback, fallback_flags);
    }
    exchange->string("description.textfield", &program->description, true);
    exchange_option(exchange, "optionnorender.checkbox", program->options, engine::ShaderProgramOption::no_render);
    exchange_option(exchange, "optionshadowcastonly.checkbox", program->extended_options, 1u << 0);
    exchange_option(exchange, "optionnoeditorrender.checkbox", program->options, engine::ShaderProgramOption::no_editor_render);
    exchange_option(exchange, "optionnonsolid.checkbox", program->options, engine::ShaderProgramOption::non_solid);
    exchange_option(exchange, "optionnofog.checkbox", program->options, engine::ShaderProgramOption::no_fog);
    exchange_option(exchange, "optionnoshadowcast.checkbox", program->options, engine::ShaderProgramOption::no_shadow_cast);
    exchange_option(exchange, "optionnoshadowreceive.checkbox", program->options, engine::ShaderProgramOption::no_shadow_receive);
    exchange_option(exchange, "optionalphapick.checkbox", program->options, engine::ShaderProgramOption::alpha_shadow);
    exchange_option(exchange, "optiontopviewonly.checkbox", program->options, engine::ShaderProgramOption::top_view_only);
    exchange_option(exchange, "optionoccluder.checkbox", program->options, engine::ShaderProgramOption::occluder);
    exchange_option(exchange, "optionfakewatersort.checkbox", program->options, engine::ShaderProgramOption::fake_water_sort);
    exchange->path_list("footstepsounds.textfield", program->directory, program->footstep_sounds);
    auto const footstep_flags = engine::gui::PathListFlag::forbids_empty_items | engine::gui::PathListFlag::exactly_minimum | engine::gui::PathListFlag::exactly_maximum;
    exchange->validate_path_list_effect("footstepsounds.textfield", footstep_flags, 0, FOOTSTEP_SOUND_COUNT);
    exchange->check_box("polygonoffset.checkbox", &polygon_offset);
    exchange->check_box("nodepthwrite.checkbox", &no_depth_write);
    exchange->integer("blendsrcfactor.combobox", &blend_source_index);
    exchange->integer("blenddstfactor.combobox", &blend_destination_index);
    if (experimental_features) {
        exchange->integer("depthfunc.combobox", &depth_function_index);
        exchange->check_box("truepbrmode.checkbox", &true_pbr_mode);
    }
    if (pbr_workflow) {
        exchange->color("pbrdiffuse.color", &pbr_diffuse_color);
        float value = program->metallic;
        exchange->float_value("metallic.slider", &value);
        program->metallic = value;
        value = program->roughness;
        exchange->float_value("roughness.slider", &value);
        program->roughness = value;
    } else {
        exchange->color("diffuse.color", &diffuse_color);
        exchange->color("specular.color", &specular_color);
        exchange->check_box("overridediffuse.checkbox", &override_diffuse);
        exchange->check_box("overridespecular.checkbox", &override_specular);
        exchange->check_box("overrideshininess.checkbox", &override_shininess);
        float value = program->shininess;
        exchange->float_value("glossiness.slider", &value);
        program->shininess = value;
    }
    exchange->check_box("linearshading.checkbox", &linear_shading);
    exchange->integer("shadermode.combobox", &shader_mode_index);
    exchange->integer("rgbgen.radiogroup", &color_source_index);
    exchange->integer("alphagen.radiogroup", &alpha_source_index);
    exchange->color("constrgbgen.color", &constant_color);
    exchange->float_value("constalphagen.textfield", &constant_alpha);
    exchange->validate_number_range_effect("constalphagen.textfield", 0.0, 1.0);
    exchange->float_value("alphagendepthfactor.textfield", &alpha_depth_factor);
    exchange->float_value("alphagendepthoffset.textfield", &alpha_depth_offset);
    exchange->check_box("reflections.checkbox", &reflections);
    exchange->check_box("bumpreflections.checkbox", &bump_reflections);
    exchange->check_box("reflectaffectedbyspecular.checkbox", &reflect_affected_by_specular);
    std::array<float, 2> fresnel = {program->fresnel_variable, program->fresnel_constant};
    exchange->float_value("fresnelvariable.textfield", &fresnel[0]);
    exchange->float_value("fresnelconst.textfield", &fresnel[1]);
    program->fresnel_variable = fresnel[0];
    program->fresnel_constant = fresnel[1];
    exchange->check_box("zfeather.checkbox", &z_feather);
    exchange->float_value("zfeatherfadedist.textfield", &z_feather_fade_distance);
    exchange->check_box("zfeatherscale.checkbox", &z_feather_scale);
    exchange->integer("transparencymode.combobox", &transparency_mode_index);
    auto reflections_view = false;
    if (get_view_boolean("reflections.checkbox", &reflections_view)) {
        exchange->path_list("reflectioncubemap.textfield", program->directory, &reflection_cube_map_files);
        auto const cube_map_flags =
            engine::gui::PathListFlag::forbids_empty_items | engine::gui::PathListFlag::allows_none | engine::gui::PathListFlag::exactly_minimum | engine::gui::PathListFlag::exactly_maximum;
        exchange->validate_path_list_effect("reflectioncubemap.textfield", cube_map_flags, CUBE_MAP_MINIMUM, CUBE_MAP_MAXIMUM);
    }
    if (exchange->direction == DataExchangeDirection::from_controls && pbr_workflow) {
        true_pbr_mode = true;
    }
}

void NL2MATEditorWindow::read_program(engine::ShaderProgram const* source) {
    auto const options = source->options;
    polygon_offset = has_flag(options, engine::ShaderProgramOption::polygon_offset);
    no_depth_write = has_flag(options, engine::ShaderProgramOption::no_depth_write);
    pbr_workflow = has_flag(options, engine::ShaderProgramOption::pbr_metallic_workflow);
    true_pbr_mode = (source->extended_options & TRUE_PBR_MODE_BIT) != 0;
    if (source->transparency_mode == engine::TransparencyMode::custom) {
        blend_source_index = blend_factor_choices.index_from_value(source->source_blend_factor);
        blend_destination_index = blend_factor_choices.index_from_value(source->destination_blend_factor);
    } else {
        blend_source_index = blend_factor_choices.index_from_value(engine::BlendFactor::source_alpha);
        blend_destination_index = blend_factor_choices.index_from_value(engine::BlendFactor::one_minus_source_alpha);
    }
    override_diffuse = has_flag(options, engine::ShaderProgramOption::diffuse);
    override_specular = has_flag(options, engine::ShaderProgramOption::specular);
    override_shininess = has_flag(options, engine::ShaderProgramOption::shininess);
    linear_shading = has_flag(options, engine::ShaderProgramOption::linear_shading);
    if (override_diffuse) {
        set_color_fractions(diffuse_color, source->diffuse_color.x, source->diffuse_color.y, source->diffuse_color.z);
    } else {
        diffuse_color = 0xff000000;
    }
    if (pbr_workflow) {
        set_color_fractions(pbr_diffuse_color, source->diffuse_color.x, source->diffuse_color.y, source->diffuse_color.z);
    } else {
        pbr_diffuse_color = 0xffffffff;
    }
    if (override_specular) {
        set_color_fractions(specular_color, source->specular_color.x, source->specular_color.y, source->specular_color.z);
    } else {
        specular_color = 0xff000000;
    }
    depth_function_index = depth_function_choices.index_from_value(source->depth_function);
    shader_mode_index = shader_mode_choices.index_from_value(source->shader_core.empty() ? ShaderMode::standard : ShaderMode::custom);
    color_source_index = color_source_choices.index_from_value(source->color_source);
    if (source->color_source == engine::ColorSource::constant) {
        set_color_fractions(constant_color, source->color_parameters.x, source->color_parameters.y, source->color_parameters.z);
    }
    alpha_source_index = alpha_source_choices.index_from_value(source->alpha_source);
    if (source->alpha_source == engine::AlphaSource::depth) {
        alpha_depth_factor = source->alpha_parameters.x;
        alpha_depth_offset = source->alpha_parameters.y;
    } else if (source->alpha_source == engine::AlphaSource::constant) {
        constant_alpha = source->alpha_parameters.x;
    }
    auto const has_reflections = has_flag(options, engine::ShaderProgramOption::any_reflection);
    reflections = has_reflections;
    bump_reflections =
        has_flag(options, engine::ShaderProgramOption::reflection_affected_by_specular) && has_flag(options, engine::ShaderProgramOption::bump_reflection);
    reflect_affected_by_specular = has_reflections && has_flag(options, engine::ShaderProgramOption::reflection_affected_by_specular);
    transparency_mode_index = transparency_mode_choices.index_from_value(source->transparency_mode);
    if (!has_reflections && source->tex_unit_count < 4) {
        z_feather = has_flag(options, engine::ShaderProgramOption::z_feather);
        z_feather_fade_distance = source->z_feather_fade_distance;
        z_feather_scale = z_feather ? has_flag(options, engine::ShaderProgramOption::z_feather_autoscale) : false;
        reflection_cube_map_files.clear();
        for (std::size_t index = 0; index < source->reflection_cube_map_faces.size(); ++index) {
            if (source->reflection_cube_map_faces[index].text.empty()) {
                break;
            }
            reflection_cube_map_files.push_back(source->reflection_cube_map_faces[index]);
        }
        return;
    }
    z_feather = false;
    z_feather_fade_distance = source->z_feather_fade_distance;
    z_feather_scale = false;
    reflection_cube_map_files.clear();
}

void NL2MATEditorWindow::write_program() {
    auto* const target = program.get();
    if (target == nullptr) {
        return;
    }
    auto options = target->options;
    auto extended_options = target->extended_options;
    options = with_flag(options, engine::ShaderProgramOption::polygon_offset, polygon_offset);
    options = with_flag(options, engine::ShaderProgramOption::no_depth_write, no_depth_write);
    options = with_flag(options, engine::ShaderProgramOption::pbr_metallic_workflow, pbr_workflow);
    extended_options = (extended_options & ~TRUE_PBR_MODE_BIT) | (true_pbr_mode ? TRUE_PBR_MODE_BIT : 0u);
    target->options = options;
    target->extended_options = extended_options;
    target->depth_function = depth_function_choices.value_at(depth_function_index);
    if (shader_mode_choices.value_at(shader_mode_index) == ShaderMode::custom) {
        get_view_string("shadertext.textfield", &target->shader_core);
    } else {
        target->shader_core.clear();
    }
    if (pbr_workflow) {
        target->diffuse_color.x = red_fraction(pbr_diffuse_color);
        target->diffuse_color.y = green_fraction(pbr_diffuse_color);
        target->diffuse_color.z = blue_fraction(pbr_diffuse_color);
        target->options |= engine::ShaderProgramOption::linear_shading | engine::ShaderProgramOption::diffuse;
    } else {
        options = with_flag(target->options, engine::ShaderProgramOption::diffuse, override_diffuse);
        options = with_flag(options, engine::ShaderProgramOption::specular, override_specular);
        options = with_flag(options, engine::ShaderProgramOption::shininess, override_shininess);
        target->diffuse_color.x = red_fraction(diffuse_color);
        target->diffuse_color.y = green_fraction(diffuse_color);
        target->diffuse_color.z = blue_fraction(diffuse_color);
        target->specular_color.x = red_fraction(specular_color);
        target->specular_color.y = green_fraction(specular_color);
        target->specular_color.z = blue_fraction(specular_color);
        target->options = with_flag(options, engine::ShaderProgramOption::linear_shading, linear_shading);
    }
    target->color_source = color_source_choices.value_at(color_source_index);
    if (target->color_source == engine::ColorSource::constant) {
        target->set_color_parameters(red_fraction(constant_color), green_fraction(constant_color), blue_fraction(constant_color), 0.0f);
    }
    target->alpha_source = alpha_source_choices.value_at(alpha_source_index);
    if (target->alpha_source == engine::AlphaSource::depth) {
        target->set_alpha_parameters(alpha_depth_factor, alpha_depth_offset, 0.0f, 0.0f);
    } else if (target->alpha_source == engine::AlphaSource::constant) {
        target->set_alpha_parameters(constant_alpha, 0.0f, 0.0f, 0.0f);
    }
    for (auto& face : target->reflection_cube_map_faces) {
        face.clear();
    }
    auto const face_count = reflection_cube_map_files.size() < static_cast<std::size_t>(MAXIMUM_CUBE_MAP_FACES) ? reflection_cube_map_files.size()
                                                                                                                 : static_cast<std::size_t>(MAXIMUM_CUBE_MAP_FACES);
    for (std::size_t index = 0; index < face_count; ++index) {
        if (reflection_cube_map_files[index].text.empty()) {
            break;
        }
        target->reflection_cube_map_faces[index].assign(reflection_cube_map_files[index]);
    }
    target->transparency_mode = transparency_mode_choices.value_at(transparency_mode_index);
    if (target->transparency_mode == engine::TransparencyMode::custom) {
        target->source_blend_factor = blend_factor_choices.value_at(blend_source_index);
        target->destination_blend_factor = blend_factor_choices.value_at(blend_destination_index);
    } else {
        target->source_blend_factor = engine::BlendFactor::one;
        target->destination_blend_factor = engine::BlendFactor::zero;
    }
    auto reflection_options = target->options & ~(engine::ShaderProgramOption::any_reflection | engine::ShaderProgramOption::reflection_affected_by_specular);
    if (reflections) {
        auto reflection_bit = engine::ShaderProgramOption::reflection;
        if (bump_reflections && target->color_source == engine::ColorSource::bump_lighting) {
            reflection_bit = engine::ShaderProgramOption::bump_reflection;
        }
        reflection_options |= reflection_bit;
        if (reflect_affected_by_specular) {
            reflection_options |= engine::ShaderProgramOption::reflection_affected_by_specular;
        }
    }
    auto cleared_options = reflection_options & ~(engine::ShaderProgramOption::z_feather | engine::ShaderProgramOption::z_feather_autoscale);
    target->options = cleared_options;
    target->z_feather_fade_distance = 1.0f;
    if (target->transparency_mode != engine::TransparencyMode::custom && target->transparency_mode != engine::TransparencyMode::fade) {
        return;
    }
    if (!z_feather) {
        return;
    }
    target->options = cleared_options | engine::ShaderProgramOption::z_feather;
    target->z_feather_fade_distance = z_feather_fade_distance;
    if (!z_feather_scale) {
        return;
    }
    target->options = reflection_options | engine::ShaderProgramOption::z_feather | engine::ShaderProgramOption::z_feather_autoscale;
}

bool NL2MATEditorWindow::validate_program(engine::JobState* job) const {
    static constexpr std::array<char const*, 11> FIRST_STAGE_MESSAGES = {
        "Cannot save: DeformVertices 'Wave' must be the first stage.",
        "Cannot save: DeformVertices 'Autosprite' must be the first stage.",
        "Cannot save: DeformVertices 'Autosprite' must be the first stage.",
        "Cannot save: DeformVertices 'Autosprite2' must be the first stage.",
        "Cannot save: DeformVertices 'Autosprite' must be the first stage.",
        "Cannot save: DeformVertices 'Autosprite' must be the first stage.",
        "Cannot save: DeformVertices 'Plant' must be the first stage.",
        "Cannot save: DeformVertices 'Autosprite' must be the first stage.",
        "Cannot save: DeformVertices 'Autosprite' must be the first stage.",
        "Cannot save: DeformVertices 'Tree It Tree' must be the first stage.",
        "Cannot save: DeformVertices 'Tree It Leaf' must be the first stage.",
    };
    auto* const target = program.get();
    if (target->deform_vertices_stage_count > 1) {
        if (target->deform_vertices_stages[0].type == engine::DeformVerticesType::plant) {
            job->add_error("Cannot save: DeformVertices 'Plant' must be the only stage.");
        }
        if (target->deform_vertices_stage_count > 1) {
            for (std::int64_t stage = 1; stage < target->deform_vertices_stage_count; ++stage) {
                auto const type = target->deform_vertices_stages[static_cast<std::size_t>(stage)].type;
                switch (type) {
                case engine::DeformVerticesType::wave:
                case engine::DeformVerticesType::autosprite:
                case engine::DeformVerticesType::autosprite2:
                case engine::DeformVerticesType::plant:
                case engine::DeformVerticesType::tree_it_tree:
                case engine::DeformVerticesType::tree_it_leaf:
                    job->add_error(FIRST_STAGE_MESSAGES[static_cast<std::size_t>(type)]);
                    break;
                default:
                    break;
                }
            }
        }
    }
    for (std::int64_t stage = 0; stage < target->deform_vertices_stage_count; ++stage) {
        auto const& deform = target->deform_vertices_stages[static_cast<std::size_t>(stage)];
        if (deform.type == engine::DeformVerticesType::wave && deform.parameters[0] <= 0.0f) {
            job->add_error("Cannot save: DeformVertices 'Wave' must have 'Wave Size' parameter larger than 0.");
        }
    }
    return !job->content().has_errors;
}

namespace {
constexpr std::size_t MAXIMUM_TITLE_NAME_LENGTH = 0x38;

constexpr std::int32_t job_message_level = 10;
}

void NL2MATEditorWindow::update_title() {
    auto* const window = this;
    if (program->file_path.text.empty()) {
        window->set_title_text(file_open ? "NL2MAT Editor - New" : "NL2MAT Editor");
        return;
    }
    std::string name;
    program->file_path.get_text(name);
    if (name.size() >= MAXIMUM_TITLE_NAME_LENGTH) {
        engine::FilePath file_name;
        program->file_path.get_file_name(file_name.text);
        file_name.get_text(name);
    }
    std::string title = "NL2MAT Editor - ";
    title.append(name.data(), name.size());
    if (modified) {
        title.push_back('*');
    }
    window->set_title(title);
}

void NL2MATEditorWindow::load(engine::JobState* job, engine::FilePath const* path) {
    engine::FilePath loaded_path;
    engine::FilePath directory;
    if (program->load(*job, *path)) {
        loaded_path.assign(*path);
        loaded_path.get_directory(directory);
        file_open = true;
    } else {
        program->reset();
        loaded_path.clear();
        directory.clear();
    }
    program->set_file_path(loaded_path);
    program->set_directory(directory);
    reload_controls();
    if (modified) {
        modified = false;
        update_title();
    }
    update_enabled_controls();
}

void NL2MATEditorWindow::open_file(engine::FilePath const* path) {
    close_file();
    engine::JobState job;
    load(&job, path);
    engine::show_job_messages(&job, job_message_level);
    auto* const browser = open_park_material_browser();
    browser->add_recent_path(*path);
}

void NL2MATEditorWindow::close_file() {
    engine::FilePath empty;
    if (modified) {
        auto const buttons = engine::gui::MessageDialogFlag::yes_no;
        auto const answer = engine::gui::MessageDialog::show_modal("Save changes?", "The file has changed since the last save. Save now?", &buttons);
        if (answer == engine::gui::DialogResult::answered_yes) {
            save();
        }
    }
    file_open = false;
    program->reset();
    program->set_file_path(empty);
    program->set_directory(empty);
    if (program != nullptr) {
        read_program(program.get());
    }
    transfer_data(false, nullptr);
    if (modified) {
        modified = false;
        update_title();
    }
    update_enabled_controls();
}

void NL2MATEditorWindow::create_new() {
    engine::FilePath result;
    engine::FilePath start;
    close_file();
    auto park_path = park_file_path();
    start.assign_moved(park_path);
    if (!start.text.empty()) {
        start.append_component("New.nl2mat");
    }
    if (!choose_file("Set NL2MAT File", ".nl2mat", "nolimits::browsematerialfile", &start, "NoLimits 2 Material file (*.nl2mat)|*.nl2mat||", &result, nullptr)) {
        return;
    }
    file_open = true;
    start.assign(result);
    initialize_material_program(program.get(), &start);
    engine::FilePath base;
    auto* const browser = open_material_browser(true, nullptr, base, false);
    browser->add_recent_path(start);
    mark_modified();
    reload_controls();
    update_enabled_controls();
}

void NL2MATEditorWindow::open_browser() {
    std::vector<engine::FilePath> selected;
    close_file();
    auto* const browser = open_park_material_browser();
    if (browser->run(&selected, false) != engine::gui::DialogResult::accepted) {
        return;
    }
    engine::JobState job;
    load(&job, selected.data());
    engine::show_job_messages(&job, job_message_level);
}

void NL2MATEditorWindow::save() {
    if (!transfer_data(true, nullptr)) {
        return;
    }
    engine::JobState job;
    write_program();
    if (validate_program(&job)) {
        program->save(job, program->file_path);
        if (modified) {
            modified = false;
            update_title();
        }
        update_enabled_controls();
    }
    engine::show_job_messages(&job, job_message_level);
}

void NL2MATEditorWindow::save_as() {
    engine::FilePath chosen;
    engine::FilePath start;
    engine::FilePath directory;
    if (!choose_file("Save NL2MAT File As", ".nl2mat", "nolimits::browsematerialfile", &start, "NoLimits 2 Material file (*.nl2mat)|*.nl2mat||", &chosen, nullptr)) {
        return;
    }
    start.assign(chosen);
    start.get_directory(directory);
    program->set_file_path(start);
    program->set_directory(directory);
    engine::FilePath base;
    auto* const browser = open_material_browser(true, nullptr, base, false);
    browser->add_recent_path(start);
    reload_controls();
    save();
    update_enabled_controls();
}

void NL2MATEditorWindow::browse_preview() {
    std::vector<engine::FilePath> chosen;
    engine::FilePath start;
    get_view_path("preview.textfield", program->directory, &start);
    if (start.text.empty()) {
        start.assign(program->directory);
        start.append_component("preview.jpg");
    }
    engine::IntrusivePointer<engine::gui::BitmapPreviewLoader> loader{new engine::gui::BitmapPreviewLoader(true)};
    auto const* const filter = bitmap_file_filter(false);
    engine::gui::FileDialogFlag const flags{};
    if (choose_existing_files("Select Preview File", nullptr, nullptr, &start, filter, &chosen, loader.get(), &flags)) {
        set_view_path("preview.textfield", program->directory, chosen.front(), false, false);
        mark_modified();
    }
}

void NL2MATEditorWindow::browse_fallback() {
    std::vector<engine::FilePath> selected;
    engine::FilePath start;
    get_view_path("fallback.textfield", program->directory, &start);
    if (start.text.empty()) {
        start.assign(program->directory);
        start.append_component("material.nl2mat");
    }
    auto* const browser = open_material_browser(false, nullptr, start, true);
    if (browser->run(&selected, false) != engine::gui::DialogResult::accepted) {
        return;
    }
    set_view_path("fallback.textfield", program->directory, selected.front(), false, false);
    mark_modified();
}

void NL2MATEditorWindow::browse_reflection_cube_map() {
    if (program == nullptr) {
        return;
    }
    std::vector<engine::FilePath> selected;
    auto* const browser = open_texture_browser("Material Base", &program->directory, true, true, false, false);
    get_view_path_list("reflectioncubemap.textfield", program->directory, &selected);
    if (browser->run(&selected, true) != engine::gui::DialogResult::accepted) {
        return;
    }
    if (selected.empty()) {
        return;
    }
    set_view_path_list("reflectioncubemap.textfield", program->directory, selected, false, true);
}
}
