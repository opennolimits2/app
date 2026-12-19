#include "nolimits/background_plant_layer.hpp"

#include "engine/material.hpp"
#include "engine/model.hpp"
#include "engine/shader_program.hpp"
#include "nolimits/background_plant_placement.hpp"
#include "nolimits/background_recreation.hpp"

#include <algorithm>
#include <array>
#include <functional>
#include <memory>
#include <vector>

namespace nolimits {
namespace {
constexpr auto plant_program_options = engine::ShaderProgramOption::non_solid | engine::ShaderProgramOption::no_shadow_receive |
                                       engine::ShaderProgramOption::no_shadow_cast | engine::ShaderProgramOption::linear_shading;
}

void BackgroundPlantLayer::create_material() {
    material = engine::Material::create();
    auto program = engine::make_shader_program();
    program->options |= plant_program_options;
    program->set_cutout(0.5f);
    program->set_color_from_constant_lighting();
    program->set_alpha_from_vertex();
    program->options |= engine::ShaderProgramOption::diffuse | engine::ShaderProgramOption::specular;
    program->diffuse_color = {.x = 1, .y = 1, .z = 1};
    program->specular_color = {};
    auto* const color_unit = program->tex_unit(0);
    color_unit->set_map(slot.texture);
    color_unit->set_tc_gen_base();
    color_unit->wrap_mode = engine::WrapMode::clamp;
    color_unit->internal_format = engine::TextureColorSpace::srgb;
    auto* const lightmap_unit = program->tex_unit(1);
    lightmap_unit->set_engine_texture(0xb);
    lightmap_unit->set_tc_gen_lightmap_coord();
    lightmap_unit->wrap_mode = engine::WrapMode::clamp;
    program->shader_core.assign("result.rgb = lerp(color.a, tex0, tex1); result.a = tex0.a;");
    material->set_shader_program(program);
}
}
