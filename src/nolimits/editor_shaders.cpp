#include "nolimits/editor_construction.hpp"

#include "engine/file_path.hpp"
#include "engine/job_state.hpp"
#include "engine/material.hpp"
#include "engine/shader_program.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>

namespace nolimits {
namespace {
constexpr auto first_program_options = engine::ShaderProgramOption::no_fog | engine::ShaderProgramOption::non_solid |
                                       engine::ShaderProgramOption::no_shadow_receive | engine::ShaderProgramOption::no_shadow_cast |
                                       engine::ShaderProgramOption::no_pixel_clip | engine::ShaderProgramOption::no_depth_write |
                                       engine::ShaderProgramOption::linear_shading;
constexpr auto second_program_options = engine::ShaderProgramOption::no_fog | engine::ShaderProgramOption::non_solid |
                                        engine::ShaderProgramOption::no_shadow_receive | engine::ShaderProgramOption::no_shadow_cast |
                                        engine::ShaderProgramOption::no_pixel_clip | engine::ShaderProgramOption::no_depth_write |
                                        engine::ShaderProgramOption::linear_shading | engine::ShaderProgramOption::linear_rgb_to_gamma;
constexpr auto overlay_program_options = engine::ShaderProgramOption::no_fog | engine::ShaderProgramOption::non_solid |
                                         engine::ShaderProgramOption::no_shadow_receive | engine::ShaderProgramOption::no_shadow_cast |
                                         engine::ShaderProgramOption::no_pixel_clip | engine::ShaderProgramOption::linear_shading;

std::shared_ptr<engine::Shader> create_shader_of_program(engine::JobState* job, engine::Material* material) {
    engine::FilePath const directory{};
    auto flags = engine::ShaderFlag::screen_space;
    return engine::create_material_shader(*job, material, directory, nullptr, &flags, 0);
}
}

std::shared_ptr<engine::Shader> create_editor_first_shader(engine::JobState* job) {
    auto const material = engine::Material::create();
    auto const program = engine::make_shader_program();
    program->render_path = engine::RenderPath::post_fx;
    program->options |= first_program_options;
    program->set_depth_function_always();
    program->set_color_from_vertex();
    program->set_alpha_from_vertex();
    program->set_fade();
    material->set_shader_program(program);
    return create_shader_of_program(job, material.get());
}

std::shared_ptr<engine::Shader> create_editor_second_shader(engine::JobState* job) {
    auto const material = engine::Material::create();
    auto const program = engine::make_shader_program();
    program->render_path = engine::RenderPath::post_fx;
    program->options |= second_program_options;
    program->set_depth_function_always();
    program->set_color_from_vertex();
    program->set_alpha_from_vertex();
    program->set_fade();
    auto* const unit = program->tex_unit(0);
    unit->set_engine_texture(0x2f);
    unit->set_tc_gen_base();
    program->shader_core.assign("result.rgb = lerp(color.r, tex0, {1,0,0,1}); result.a = mul(color.a, tex0.a);");
    material->set_shader_program(program);
    return create_shader_of_program(job, material.get());
}

std::shared_ptr<engine::Shader> create_editor_overlay_shader(engine::JobState* job) {
    auto const material = engine::Material::create();
    auto const program = engine::make_shader_program();
    program->render_path = engine::RenderPath::forward;
    program->options |= overlay_program_options;
    program->set_color_from_vertex();
    program->set_alpha_from_vertex();
    program->set_fade();
    material->set_shader_program(program);
    return create_shader_of_program(job, material.get());
}
}
