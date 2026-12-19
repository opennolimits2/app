#include "engine/ambient_occlusion_programs.hpp"
#include "engine/render_targets.hpp"

#include "engine/file_path.hpp"
#include "engine/high_level_shader_description.hpp"
#include "engine/shader_source.hpp"
#include "engine/material.hpp"
#include "engine/material_shader.hpp"
#include "engine/pseudo_number_generator_mt19937.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/renderer.hpp"
#include "engine/scalar_math.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <string>

namespace engine {
namespace {
constexpr std::int32_t DISC_TEXTURE_SIZE = 4;
constexpr std::int32_t KERNEL_SAMPLE_COUNT = 16;
constexpr std::int32_t NO_SLOT = -1;
constexpr std::int32_t NO_COUNT = -1;
constexpr std::int32_t TEXTURE_COORDINATE_COMPONENTS = 2;

std::array<float, 4> kernel_sample(PseudoNumberGeneratorMT19937& generator, std::int32_t index) {
    auto const first = 2.0f * generator.next_fraction() + -1.0f;
    auto const second = 2.0f * generator.next_fraction() + -1.0f;
    auto const x = clamped(first, -1.0f, 1.0f);
    auto const y = clamped(second, -1.0f, 1.0f);
    auto const height = generator.next_fraction() * 0.9f + 0.1f;
    auto const square_y = y * y;
    auto const planar = x * x + square_y;
    auto const length = std::sqrt(height * height + planar);
    std::array<float, 3> direction = {};
    if (!(length < 2.3841858e-7f)) {
        auto const reciprocal = 1.0f / length;
        direction = {x * reciprocal, y * reciprocal, height * reciprocal};
    }
    auto const position = static_cast<float>(index) / 15.0f;
    auto const curve = std::pow(position, 1.6f);
    auto const scale = (1.0f - curve) * 0.1f + curve;
    return {direction[0], direction[1], direction[2], scale};
}




void build_ssao_shader(std::shared_ptr<Shader>& shader,JobState& job, std::string const& vertex_defines, std::string const& pixel_defines,
                       std::string const& include_text, bool multisampled) {
    auto program = HighLevelShaderDescription::create(vertex_defines + "\n#define SSAO_SHADER\n", pixel_defines + "\n#define SSAO_SHADER\n");
    auto& high_level = *program.get();
    high_level.declare_texture("depthTex");
    high_level.declare_texture("kernelTex");
    if (multisampled) {
        high_level.declare_multisampled_texture("normalTex");
    } else {
        high_level.declare_texture("normalTex");
    }
    high_level.declare_full_screen_vertex();
    high_level.declare_varying("tc1", TEXTURE_COORDINATE_COMPONENTS, NO_SLOT);
    high_level.add_constant_buffer(ShaderStage::vertex, "VSStates")->declare_uniform("u_texSize", NO_COUNT);
    auto* const pixel_states = high_level.add_constant_buffer(ShaderStage::pixel, "PSStates");
    pixel_states->declare_uniform("u_projMatrix", 4);
    pixel_states->declare_uniform("u_screenToPosParams", 3);
    pixel_states->declare_uniform("u_vpScaleAndBias", NO_COUNT);
    pixel_states->declare_uniform("u_kernel", 16);
    high_level.set_stage_text(ShaderStage::vertex, &include_text);
    high_level.set_stage_text(ShaderStage::pixel, &include_text);
    std::string vertex_code("  genVertexVS(a_position, svPosition, a_texcoord, tc0, tc1, u_texSize.xy);\n");
    std::string pixel_code("  col = computePlusSSAO_PS(kernelTex, depthTex, normalTex, tc0, tc1, u_screenToPosParams, svPosition.xy, u_vpScaleAndBias);\n");
    high_level.set_vertex_code(&vertex_code);
    high_level.set_pixel_code(&pixel_code, "col", true);
    ShaderSource source;
    source.text.append("nl3drenderprogram.1.0\n{\n  float3 array0 = pos;\n  float2 array1 = texcoord0;\n  startPass(\"postFXWithDSPass\", attrib0=array0, "
    "attrib1=array1)\n  {\n    depthFunc(always);\n    noDepthWrite();\n    bindHighLevelShaders();\n    setHighLevelUniform(\"User0\", "
    "\"u_texSize\", \"VSStates\");\n    setHighLevelUniform(\"User1..4\", \"u_projMatrix\", \"PSStates\");\n    setHighLevelUniform(\"User5..7\", "
    "\"u_screenToPosParams\", \"PSStates\");\n    setHighLevelUniform(\"User8\", \"u_vpScaleAndBias\", \"PSStates\");\n    "
    "setHighLevelUniform(\"User9..24\", \"u_kernel\", \"PSStates\");\n");
    source.text.append(Renderer::instance()->get_boolean(RendererBoolean::separate_sampler_registers) ? "    setSampler(\"PointAndClampSampler\", point, clamp);\n    setSampler(\"PointAndRepeatSampler\", point, repeat);\n    startTex();\n      "
    "useTexReg(\"depthTex\");\n      bindMapTex(user0);\n      noSamplerFromTex();\n    nextTex();\n      useTexReg(\"kernelTex\");\n      "
    "bindMapTex(user1);\n      noSamplerFromTex();\n    nextTex();\n      useTexReg(\"normalTex\");\n      bindMapTex(user2);\n      "
    "noSamplerFromTex();\n"
                                                                                                         : "    startTex();\n      useTexReg(\"depthTex\");\n      bindMapTex(user0);\n    nextTex();\n      useTexReg(\"kernelTex\");\n      "
    "bindMapTex(user1);\n    nextTex();\n      useTexReg(\"normalTex\");\n      bindMapTex(user2);\n");
    source.text.append("  }\n}\n");
    shader = program->compile_shader(job, source);
}

}




bool AmbientOcclusionPrograms::create(JobState& job, bool use_multisampling) {
    rotation_disc_texture = create_rotation_disc_texture(DISC_TEXTURE_SIZE, DISC_TEXTURE_SIZE, 0.0f, engine::radians(360.0f));
    multisampled = use_multisampling;
    PseudoNumberGeneratorMT19937 generator(0x1571);
    for (std::int32_t index = 0; index < KERNEL_SAMPLE_COUNT; ++index) {
        ambient_occlusion_kernel[static_cast<std::size_t>(index)] = kernel_sample(generator, index);
    }
    std::string include_text;
    if (!load_text_file(job, FilePath("base:data/shaders/posteffects/ssao.h"), include_text, true)) {
        return false;
    }
    include_text.push_back('\n');
    std::string common_defines;
    common_defines.append("#define COMPRESSED_NORMAL\n");
    common_defines.append("#define USE_UNIFORM_KERNEL_HACK\n");
    if (use_multisampling) {
        common_defines.append("#define NORMALMAP_IS_MSAA\n");
    }
    common_defines.append("#define N_ROTATING_DISC_TEX_SIZE ");
    common_defines.append(std::to_string(DISC_TEXTURE_SIZE));
    common_defines.append("\n");
    std::string vertex_defines;
    vertex_defines.assign("#define COMPILE_VS_ONLY\n");
    std::string pixel_defines;
    pixel_defines.assign("#define COMPILE_PS_ONLY\n");
    vertex_defines.append(common_defines);
    pixel_defines.append(common_defines);
    build_ssao_shader(ssao_shader, job, vertex_defines, pixel_defines, include_text, use_multisampling);
    auto program = HighLevelShaderDescription::create(vertex_defines + "\n#define BLUR_SHADER\n", pixel_defines + "\n#define BLUR_SHADER\n");
    auto& high_level = *program.get();
    high_level.declare_texture("depthTex");
    high_level.declare_texture("aoTex");
    high_level.declare_full_screen_vertex();
    high_level.add_constant_buffer(ShaderStage::pixel, "PSStates")->declare_uniform("u_invTexSize", NO_COUNT);
    high_level.set_stage_text(ShaderStage::vertex, &include_text);
    high_level.set_stage_text(ShaderStage::pixel, &include_text);
    std::string vertex_code("  genVertexBlurVS(a_position, svPosition, a_texcoord, tc0);\n");
    std::string pixel_code("  col = genBlurMapPS(aoTex, depthTex, tc0, u_invTexSize.xy);\n");
    high_level.set_vertex_code(&vertex_code);
    high_level.set_pixel_code(&pixel_code, "col", false);
    ShaderSource source;
    source.text.append("nl3drenderprogram.1.0\n{\n  float3 array0 = pos;\n  float2 array1 = texcoord0;\n  startPass(\"postFXWithDSPass\", attrib0=array0, "
    "attrib1=array1)\n  {\n    depthFunc(always);\n    noDepthWrite();\n    bindHighLevelShaders();\n    setHighLevelUniform(\"User0\", "
    "\"u_invTexSize\", \"PSStates\");\n");
    source.text.append(Renderer::instance()->get_boolean(RendererBoolean::separate_sampler_registers) ? "    setSampler(\"PointAndClampSampler\", point, clamp);\n    setSampler(\"LinearAndClampSampler\", linear, clamp);\n    startTex();\n      "
    "useTexReg(\"depthTex\");\n      bindMapTex(user0);\n      noSamplerFromTex();\n    nextTex();\n      useTexReg(\"aoTex\");\n      "
    "bindMapTex(user1);\n      noSamplerFromTex();\n"
                                                                                                         : "    startTex();\n      useTexReg(\"depthTex\");\n      bindMapTex(user0);\n    nextTex();\n      useTexReg(\"aoTex\");\n      "
    "bindMapTex(user1);\n");
    source.text.append("  }\n}\n");
    blur_shader = program->compile_shader(job, source);
    return rotation_disc_texture != nullptr && ssao_shader != nullptr && blur_shader != nullptr;
}
}
