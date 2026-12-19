#include "engine/file_path.hpp"
#include "engine/job_state.hpp"
#include "engine/material.hpp"
#include "engine/shader_program.hpp"
#include "nolimits/park_environment.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>

namespace nolimits {

namespace {

constexpr auto moon_blended_options = engine::ShaderProgramOption::no_fog | engine::ShaderProgramOption::non_solid |
                                      engine::ShaderProgramOption::no_shadow_receive | engine::ShaderProgramOption::no_shadow_cast |
                                      engine::ShaderProgramOption::no_pixel_clip | engine::ShaderProgramOption::no_depth_write |
                                      engine::ShaderProgramOption::linear_shading | engine::ShaderProgramOption::linear_rgb_to_gamma;
constexpr auto moon_additive_options = engine::ShaderProgramOption::no_fog | engine::ShaderProgramOption::non_solid |
                                       engine::ShaderProgramOption::no_shadow_receive | engine::ShaderProgramOption::no_shadow_cast |
                                       engine::ShaderProgramOption::no_pixel_clip | engine::ShaderProgramOption::no_depth_write |
                                       engine::ShaderProgramOption::linear_shading;
constexpr std::uint16_t moon_texture_flags = 5;
constexpr auto moon_shader_flags = engine::ShaderFlag::screen_space | engine::ShaderFlag::float_color;

std::shared_ptr<engine::Shader> create_moon_shader(engine::JobState& job, std::shared_ptr<engine::ShaderProgram> const& program,
                                                 engine::Material* material, engine::ShaderFlag shader_flags = moon_shader_flags) {
    material->set_shader_program(program);
    engine::FilePath const directory;
    auto flags = shader_flags;
    return engine::create_material_shader(job, material, directory, nullptr, &flags, 0);
}

void prepare_moon_texture_unit(engine::ShaderProgram& program, engine::FilePath const& path) {
    auto* const unit = program.tex_unit(0);
    unit->texture_flags |= moon_texture_flags;
    unit->set_tc_gen_base();
    unit->set_map(path);
    unit->wrap_mode = engine::WrapMode::clamp;
}

constexpr auto sun_options = engine::ShaderProgramOption::no_fog | engine::ShaderProgramOption::no_shadow_receive |
                             engine::ShaderProgramOption::no_shadow_cast | engine::ShaderProgramOption::no_depth_write |
                             engine::ShaderProgramOption::linear_shading | engine::ShaderProgramOption::linear_rgb_to_gamma;
constexpr auto halo_options = engine::ShaderProgramOption::no_fog | engine::ShaderProgramOption::non_solid |
                              engine::ShaderProgramOption::no_shadow_receive | engine::ShaderProgramOption::no_shadow_cast |
                              engine::ShaderProgramOption::no_pixel_clip | engine::ShaderProgramOption::no_depth_write |
                              engine::ShaderProgramOption::linear_shading | engine::ShaderProgramOption::linear_rgb_to_gamma;
constexpr auto flare_options = engine::ShaderProgramOption::no_fog | engine::ShaderProgramOption::non_solid |
                               engine::ShaderProgramOption::no_shadow_receive | engine::ShaderProgramOption::no_shadow_cast |
                               engine::ShaderProgramOption::no_pixel_clip | engine::ShaderProgramOption::no_depth_write |
                               engine::ShaderProgramOption::linear_shading;
constexpr std::int32_t FLARE_COUNT = 6;
constexpr std::size_t FLARE_NAME_CAPACITY = 0x100;

void prepare_sun_texture_unit(engine::ShaderProgram& program, engine::FilePath const& directory, char const* name) {
    auto* const unit = program.tex_unit(0);
    unit->texture_flags |= moon_texture_flags;
    unit->set_tc_gen_base();
    engine::FilePath full = directory;
    full.append_component(name);
    unit->set_map(full);
    unit->wrap_mode = engine::WrapMode::clamp;
}

}

void load_sun_textures(engine::SunEntity* sun, engine::JobState& job, engine::FilePath const& path, float first_size, float second_size) {
    sun->billboard_size = second_size;
    sun->billboard_distance = first_size;
    sun->glow_extent = {.x = second_size, .y = second_size};
    sun->flare_shader.reset();
    sun->glow_shader.reset();
    for (auto& shader : sun->flare_shaders) {
        shader.reset();
    }
    {
        auto const created = engine::Material::create();
        auto program = engine::make_shader_program();
        program->options |= sun_options;
        program->render_path = engine::RenderPath::forward;
        program->set_color_from_vertex();
        program->set_alpha_from_vertex();
        program->set_fade();
        prepare_sun_texture_unit(*program, path, "sun.png");
        sun->flare_shader = create_moon_shader(job, program, created.get());
    }
    {
        auto const created = engine::Material::create();
        auto program = engine::make_shader_program();
        program->options |= halo_options;
        program->render_path = engine::RenderPath::forward;
        program->set_color_from_vertex();
        program->set_alpha_from_vertex();
        program->set_fade();
        prepare_sun_texture_unit(*program, path, "halo.png");
        program->shader_core.clear();
        program->shader_core.append("result.rgb = color;\n");
        program->shader_core.append("result.a = mul(tex0.r, color.a);\n");
        program->shader_core.shrink_to_fit();
        sun->glow_shader = create_moon_shader(job, program, created.get());
    }
    for (std::int32_t flare = 1; flare <= FLARE_COUNT; ++flare) {
        auto const created = engine::Material::create();
        auto program = engine::make_shader_program();
        program->options |= flare_options;
        program->render_path = engine::RenderPath::forward;
        program->set_color_from_vertex();
        program->set_alpha_from_vertex();
        program->set_add();
        program->set_depth_function_always();
        auto* const unit = program->tex_unit(0);
        unit->texture_flags |= moon_texture_flags;
        unit->set_tc_gen_base();
        std::array<char, FLARE_NAME_CAPACITY> name;
        std::snprintf(name.data(), name.size(), "flare%d.png", flare);
        engine::FilePath full = path;
        full.append_component(name.data());
        unit->set_map(full);
        unit->wrap_mode = engine::WrapMode::clamp;
        sun->flare_shaders[static_cast<std::size_t>(flare) - 1] = create_moon_shader(job, program, created.get(), engine::ShaderFlag::screen_space);
    }
}

void load_moon_texture(engine::MoonEntity* moon, engine::JobState& job, engine::FilePath const& path, float first_size, float second_size) {
    moon->first_shader.reset();
    moon->second_shader.reset();
    moon->billboard_size = second_size;
    moon->billboard_distance = first_size;
    {
        auto const created = engine::Material::create();
        auto program = engine::make_shader_program();
        program->options |= moon_blended_options;
        program->render_path = engine::RenderPath::forward;
        program->set_color_from_vertex();
        program->set_alpha_from_vertex();
        program->set_fade();
        prepare_moon_texture_unit(*program, path);
        moon->first_shader = create_moon_shader(job, program, created.get());
    }
    {
        auto const created = engine::Material::create();
        auto program = engine::make_shader_program();
        program->options |= moon_additive_options;
        program->render_path = engine::RenderPath::forward;
        program->set_color_from_vertex();
        program->set_alpha_from_vertex();
        program->set_custom_blend(engine::BlendFactor::source_alpha, engine::BlendFactor::one);
        prepare_moon_texture_unit(*program, path);
        moon->second_shader = create_moon_shader(job, program, created.get());
    }
}

}
