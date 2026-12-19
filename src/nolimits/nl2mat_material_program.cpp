#include "nolimits/nl2mat_material_program.hpp"

#include "engine/file_path.hpp"
#include "engine/shader_program.hpp"

#include <cstdint>

namespace nolimits {

namespace {

constexpr std::uint32_t physically_based_extended_options = 0x40;

}

void initialize_material_program(engine::ShaderProgram* program, engine::FilePath const* path) {
    engine::FilePath directory;
    program->set_file_path(*path);
    path->get_directory(directory);
    program->set_directory(directory);
    program->set_color_from_standard_lighting();
    program->reset_tex_units();
    program->tex_unit(0)->set_material_texture();
    program->set_constant_alpha(1.0f);
    program->options |= engine::ShaderProgramOption::diffuse | engine::ShaderProgramOption::linear_shading | engine::ShaderProgramOption::pbr_metallic_workflow;
    program->extended_options |= physically_based_extended_options;
    program->metallic = 0.0f;
    program->roughness = 1.0f;
    program->diffuse_color = {.x = 1.0f, .y = 1.0f, .z = 1.0f};
    program->specular_color = {.x = 1.0f, .y = 1.0f, .z = 1.0f};
    program->shininess = 42.0f;
}

}
