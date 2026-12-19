#include "engine/object_material.hpp"

#include "engine/allege.hpp"
#include "engine/collada/scene_conversion.hpp"
#include "engine/color.hpp"
#include "engine/file_path.hpp"
#include "engine/log_function.hpp"
#include "engine/material.hpp"
#include "engine/node.hpp"
#include "engine/object_file_data.hpp"
#include "engine/shader_program.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {
void ObjectMaterial::configure(Material* material, FilePath const& directory, FilePath& texture_path) const {
    auto program = make_shader_program();
    material->set_shader_program(program);
    auto alpha = 1.0f;
    auto const& filter = transmission_filter;
    if (has_transmission_filter && !(filter[0] == 1.0f && filter[1] == 1.0f && filter[2] == 1.0f)) {
        auto const average = (filter[0] + filter[1] + filter[2]) / 3.0f;
        alpha = average > 0.0f ? std::fmin(average, 1.0f) : 0.0f;
    } else if (has_dissolve) {
        alpha = dissolve;
    } else if (has_transparency) {
        alpha = 1.0f - transparency;
    }
    if (!texture_names[0].empty()) {
        resolve_object_file_texture_path(texture_path, directory, texture_names[0]);
        if (!texture_path.text.empty()) {
            material->set_texture(texture_path);
            auto* const unit = program->tex_unit(0);
            unit->set_map(texture_path);
            unit->set_tc_gen_base();
            program->diffuse_color = {.x = 1.0f, .y = 1.0f, .z = 1.0f};
            program->options |= ShaderProgramOption::diffuse;
            program->set_color_from_standard_lighting();
            program->shader_core.assign("result.rgb = tex0; result.a = color.a;");
        } else {
            program->diffuse_color = {.x = 1.0f, .y = 1.0f, .z = 1.0f};
            program->set_color_from_standard_lighting();
            program->shader_core.assign("result.rgb = {1,1,1,1}; result.a = color.a;");
        }
        program->apply_alpha(alpha);
    } else if (has_diffuse) {
        PackedColor color;
        color.set_from_linear_rgb({.x = diffuse[0], .y = diffuse[1], .z = diffuse[2]});
        color.set_alpha_fraction(alpha);
        material->color = color.channels;
        program->set_color_from_standard_lighting();
        program->diffuse_color = {.x = linear_to_srgb(diffuse[0]), .y = linear_to_srgb(diffuse[1]), .z = linear_to_srgb(diffuse[2])};
        program->options |= ShaderProgramOption::diffuse;
        program->shader_core.assign("result.rgb = color; result.a = color.a;");
        program->apply_alpha(alpha);
        log_verbose("Mat: %s %s %f\n", material->name.c_str(), color.channels_text().c_str(), static_cast<double>(alpha));
    }
    if (has_specular) {
        program->specular_color = {.x = linear_to_srgb(specular[0]), .y = linear_to_srgb(specular[1]), .z = linear_to_srgb(specular[2])};
    } else {
        program->specular_color = {.x = 0, .y = 0, .z = 0};
    }
    program->options |= ShaderProgramOption::specular;
    program->shininess = 50.0f;
    if (has_shininess) {
        program->shininess = shininess;
    }
    program->options |= ShaderProgramOption::shininess;
    if (has_illumination_model && illumination_model == 3) {
        program->options |= ShaderProgramOption::reflection;
    }
}
}
