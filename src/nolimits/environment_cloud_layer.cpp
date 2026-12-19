#include "nolimits/environment_cloud_layer.hpp"

#include "engine/file_path.hpp"
#include "engine/program_environment.hpp"
#include "engine/shader_program.hpp"
#include "nolimits/background.hpp"
#include "nolimits/background_recreation.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/scene_object_instance.hpp"

#include <array>
#include <cstdint>
#include <memory>

namespace nolimits {
namespace {
constexpr auto cloud_program_options = engine::ShaderProgramOption::no_fog | engine::ShaderProgramOption::no_shadow_receive |
                                       engine::ShaderProgramOption::no_shadow_cast | engine::ShaderProgramOption::no_pixel_clip |
                                       engine::ShaderProgramOption::no_depth_write | engine::ShaderProgramOption::linear_shading |
                                       engine::ShaderProgramOption::cloud_layer;

constexpr std::uint16_t texture_unit_flags = 5;
}

std::shared_ptr<engine::ShaderProgram> EnvironmentCloudLayer::cloud_layer_program() const {
    auto program = engine::make_shader_program();
    program->render_path = engine::RenderPath::forward;
    program->sort_order = engine::SortOrder::opaque;
    program->options |= cloud_program_options;
    program->set_fade();
    program->set_color_from_entity();
    program->set_constant_alpha(1.0f);
    auto* const base_unit = program->tex_unit(0);
    base_unit->texture_flags |= texture_unit_flags;
    base_unit->set_tc_gen_base();
    base_unit->set_map(texture);
    base_unit->wrap_mode = engine::WrapMode::repeat;
    base_unit->add_tc_mod_stage()->set_scale(scale, scale);
    base_unit->add_tc_mod_stage()->set_dynamic_scroll(scroll, scroll);
    auto* const fade_unit = program->tex_unit(1);
    fade_unit->texture_flags |= texture_unit_flags;
    engine::Vector3<float> const generation_s = {.x = 1.0f, .y = 0.0f, .z = 0.0f};
    engine::Vector3<float> const generation_t = {.x = 0.0f, .y = 0.0f, .z = -1.0f};
    fade_unit->set_tc_gen_vector(generation_s, generation_t);
    engine::Vector3<float> const transform_s = {.x = 0.025f, .y = 0.0f, .z = 0.5f};
    engine::Vector3<float> const transform_t = {.x = 0.0f, .y = 0.025f, .z = 0.5f};
    fade_unit->add_tc_mod_stage()->set_transform(transform_s, transform_t);
    {
        engine::FilePath const fade_path("base:data/objects/clouds/cloudfade.tga");
        fade_unit->set_map(fade_path);
    }
    fade_unit->wrap_mode = engine::WrapMode::clamp;
    program->shader_core.assign("tmp0 = mul(color, tex0); result = mul(tmp0, tex1);");
    return program;
}
}
