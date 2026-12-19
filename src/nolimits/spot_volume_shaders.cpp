#include "nolimits/renderer_objects.hpp"

#include "engine/csv_helper.hpp"
#include "engine/file_path.hpp"
#include "engine/high_level_shader_description.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/material.hpp"
#include "engine/material_shader.hpp"
#include "engine/renderer.hpp"
#include "engine/shader_defines.hpp"
#include "engine/shader_program_flags.hpp"
#include "engine/shader_source.hpp"
#include "nolimits/main.hpp"
#include "nolimits/settings.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace nolimits {

namespace {

using engine::HighLevelShaderDescription;
using engine::JobState;
using engine::Shader;

constexpr std::int32_t NO_COUNT = -1;
constexpr std::int32_t POSITION_COMPONENTS = 4;
constexpr std::int32_t TEXTURE_COORDINATE_COMPONENTS = 2;
constexpr std::int32_t MATRIX_ROWS = 4;
constexpr std::int32_t FRUSTUM_POINT_COUNT = 8;
constexpr std::uint64_t inside_mask = 0xff;
constexpr std::uint64_t shadow_mask = 0xff00;
constexpr std::uint64_t cookie_mask = 0xff0000;
constexpr std::uint64_t LIGHT_PROJECTION_MASK = 0xffff00;

char const* quality_define(LightShaftQuality quality) {
    if (quality == LightShaftQuality::low) {
        return "#define QUALITY_LOW\n";
    }
    if (quality == LightShaftQuality::medium) {
        return "#define QUALITY_MEDIUM\n";
    }
    return "#define QUALITY_HIGH\n";
}

char const* spot_pixel_code(bool inside, bool shadow, bool cookie) {
    if (inside) {
        if (shadow) {
            return cookie ? "  col = genPixelInsideWithShadowAndCookiePS(svPosition.xy, v_eyecoord, planes, spotPosEye.xyz, spotEyeDirAndCutoffCos, spotAttenuation, u_depthTex, volumeColorAndExponent, u_winToDepthTC, u_shadowTex, u_cookieTex, u_lightProjMatrix);\n" : "  col = genPixelInsideWithShadowPS(svPosition.xy, v_eyecoord, planes, spotPosEye.xyz, spotEyeDirAndCutoffCos, spotAttenuation, u_depthTex, volumeColorAndExponent, u_winToDepthTC, u_shadowTex, u_lightProjMatrix);\n";
        }
        return cookie ? "  col = genPixelInsideWithCookiePS(svPosition.xy, v_eyecoord, planes, spotPosEye.xyz, spotEyeDirAndCutoffCos, spotAttenuation, u_depthTex, volumeColorAndExponent, u_winToDepthTC, u_cookieTex, u_lightProjMatrix);\n" : "  col = genPixelInsidePS(svPosition.xy, v_eyecoord, planes, spotPosEye.xyz, spotEyeDirAndCutoffCos, spotAttenuation, u_depthTex, volumeColorAndExponent, u_winToDepthTC);\n";
    }
    if (shadow) {
        return cookie ? "  col = genPixelWithShadowAndCookiePS(svPosition.xy, v_eyecoord, planes, spotPosEye.xyz, spotEyeDirAndCutoffCos, spotAttenuation, u_depthTex, volumeColorAndExponent, u_winToDepthTC, u_shadowTex, u_cookieTex, u_lightProjMatrix);\n" : "  col = genPixelWithShadowPS(svPosition.xy, v_eyecoord, planes, spotPosEye.xyz, spotEyeDirAndCutoffCos, spotAttenuation, u_depthTex, volumeColorAndExponent, u_winToDepthTC, u_shadowTex, u_lightProjMatrix);\n";
    }
    return cookie ? "  col = genPixelWithCookiePS(svPosition.xy, v_eyecoord, planes, spotPosEye.xyz, spotEyeDirAndCutoffCos, spotAttenuation, u_depthTex, volumeColorAndExponent, u_winToDepthTC, u_cookieTex, u_lightProjMatrix);\n" : "  col = genPixelPS(svPosition.xy, v_eyecoord, planes, spotPosEye.xyz, spotEyeDirAndCutoffCos, spotAttenuation, u_depthTex, volumeColorAndExponent, u_winToDepthTC);\n";
}

void append_spot_samplers(std::string& text, bool separate, bool shadow, bool cookie) {
    if (separate) {
        text.append("    setSampler(\"LinearAndClampSampler\", linear, clamp);\n");
        text.append("    setSampler(\"PointAndClampSampler\", point, clamp);\n");
        if (shadow) {
            text.append("    setSampler(\"ShadowSampler\", linear_shadow, clamp);\n");
        }
        text.append("    startTex();\n");
        text.append("      useTexReg(\"u_depthTex\");\n");
        text.append("      bindMapTex(globalTex(\"globalEyeDepthTex\"));\n");
        text.append("      noSamplerFromTex();\n");
        if (shadow) {
            text.append("    nextTex();\n");
            text.append("      useTexReg(\"u_shadowTex\");\n");
            text.append("      bindMapTex(user0);\n");
            text.append("      noSamplerFromTex();\n");
        }
        if (cookie) {
            text.append("    nextTex();\n");
            text.append("      useTexReg(\"u_cookieTex\");\n");
            text.append("      bindMapTex(user1);\n");
            text.append("      noSamplerFromTex();\n");
        }
        return;
    }
    text.append("    startTex();\n");
    text.append("      useTexReg(\"u_depthTex\");\n");
    text.append("      bindMapTex(globalTex(\"globalEyeDepthTex\"));\n");
    if (shadow) {
        text.append("    nextTex();\n");
        text.append("      useTexReg(\"u_shadowTex\");\n");
        text.append("      bindMapTex(user0);\n");
    }
    if (cookie) {
        text.append("    nextTex();\n");
        text.append("      useTexReg(\"u_cookieTex\");\n");
        text.append("      bindMapTex(user1);\n");
    }
}

void declare_god_ray_program(HighLevelShaderDescription& program, char const* texture_name) {
    program.declare_texture(texture_name);
    program.declare_attribute("a_position", POSITION_COMPONENTS);
    program.declare_attribute("texcoordIn", TEXTURE_COORDINATE_COMPONENTS);
    program.declare_varying("svPosition", POSITION_COMPONENTS, NO_COUNT);
    program.declare_varying("tc0", TEXTURE_COORDINATE_COMPONENTS, NO_COUNT);
    auto* const pixel_states = program.add_constant_buffer(engine::ShaderStage::pixel, "PSStates");
    pixel_states->declare_uniform("lightPositionTC", NO_COUNT);
    pixel_states->declare_uniform("params", NO_COUNT);
}

}

void create_spot_volume_shader(JobState& job, std::uint64_t flags, std::int32_t forward_pass, PointLightVolume* volume) {
    volume->clear();
    std::string include_text;
    {
        engine::FilePath const path("base:data/shaders/spotvolume/spotvolume2.h");
        if (!engine::load_text_file(job, path, include_text, true)) {
            return;
        }
    }
    include_text.push_back('\n');
    std::string quality_defines;
    quality_defines.assign(quality_define(settings()->light_shaft_quality));
    auto* const renderer = engine::Renderer::instance();
    auto const inside = (flags & inside_mask) != 0;
    auto const shadow = (flags & shadow_mask) != 0;
    auto const cookie = (flags & cookie_mask) != 0;
    std::string vertex_defines("#define INDEXED_FRUSTUM_POINTS_RENDERING\n");
    std::string pixel_defines(inside ? "#define SPOT_INSIDE\n" : "#define SPOT_OUTSIDE\n");
    pixel_defines.append("#define LINEAR_INPUT\n");
    pixel_defines.append("#define LINEAR_RESULT\n");
    vertex_defines.append(quality_defines);
    pixel_defines.append(quality_defines);
    auto program = engine::HighLevelShaderDescription::create_stage_only(vertex_defines, pixel_defines);
    auto& high_level = *program.get();
    high_level.declare_texture("u_depthTex");
    if (shadow) {
        high_level.declare_shadow_texture("u_shadowTex");
    }
    if (cookie) {
        high_level.declare_texture("u_cookieTex");
    }
    high_level.declare_attribute("a_position", POSITION_COMPONENTS);
    high_level.declare_varying("svPosition", POSITION_COMPONENTS, NO_COUNT);
    high_level.declare_varying("v_eyecoord", 3, NO_COUNT);
    auto* const vertex_states = high_level.add_constant_buffer(engine::ShaderStage::vertex, "VSStates");
    vertex_states->declare_uniform("projMatrix", MATRIX_ROWS);
    vertex_states->declare_uniform("frustumPoints", FRUSTUM_POINT_COUNT);
    auto* const pixel_states = high_level.add_constant_buffer(engine::ShaderStage::pixel, "PSStates");
    pixel_states->declare_uniform("planes", 6);
    pixel_states->declare_uniform("spotPosEye", NO_COUNT);
    pixel_states->declare_uniform("spotEyeDirAndCutoffCos", NO_COUNT);
    pixel_states->declare_uniform("spotAttenuation", NO_COUNT);
    pixel_states->declare_uniform("volumeColorAndExponent", NO_COUNT);
    pixel_states->declare_uniform("u_winToDepthTC", NO_COUNT);
    auto const light_projection = (flags & LIGHT_PROJECTION_MASK) != 0;
    if (light_projection) {
        pixel_states->declare_uniform("u_lightProjMatrix", MATRIX_ROWS);
    }
    high_level.set_stage_text(engine::ShaderStage::vertex, &include_text);
    high_level.set_stage_text(engine::ShaderStage::pixel, &include_text);
    {
        std::string vertex_code("  genVertexVS(a_position, svPosition, v_eyecoord, projMatrix, frustumPoints);\n");
        high_level.set_vertex_code(&vertex_code);
    }
    {
        std::string pixel_code(spot_pixel_code(inside, shadow, cookie));
        high_level.set_pixel_code(&pixel_code, "col", true);
    }
    engine::ShaderSource source;
    source.text.append("nl3drenderprogram.1.0\n{\n  float3 array0 = pos;\n");
    source.text.append(forward_pass != 0 ? "  startPass(\"forwardPass\", attrib0=array0)\n" : "  startPass(\"postFXPass\", attrib0=array0)\n");
    source.text.append("  {\n    noDepthWrite();\n    blendFuncAdd();\n");
    if (inside) {
        source.text.append("    depthFunc(always);\n");
    }
    if (forward_pass != 0) {
        source.text.append("    stencilTest\n    {\n      stencilOp(keep, keep, keep);\n      stencilFunc(equal, 0, 255);\n    }\n");
    }
    source.text.append("    bindHighLevelShaders();\n    setHighLevelUniform(\"state.matrix.projection\", \"projMatrix\", \"VSStates\");\n    setHighLevelUniform(\"User0..5\", \"planes\", \"PSStates\");\n    setHighLevelUniform(\"User6\", \"spotPosEye\", \"PSStates\");\n    setHighLevelUniform(\"User7\", \"spotEyeDirAndCutoffCos\", \"PSStates\");\n    setHighLevelUniform(\"User8\", \"spotAttenuation\", \"PSStates\");\n    setHighLevelUniform(\"User9\", \"volumeColorAndExponent\", \"PSStates\");\n    setHighLevelUniform(\"winCoordToScreenTex_Param\", \"u_winToDepthTC\", \"PSStates\");\n");
    if (light_projection) {
        source.text.append("    setHighLevelUniform(\"User10..13\", \"u_lightProjMatrix\", \"PSStates\");\n");
    }
    source.text.append("    setHighLevelUniform(\"User14..21\", \"frustumPoints\", \"VSStates\");\n");
    append_spot_samplers(source.text, renderer->get_boolean(engine::RendererBoolean::separate_sampler_registers), shadow, cookie);
    source.text.append("  }\n}\n");
    auto const material = engine::Material::create();
    auto program_flags = program->shader_flags(renderer, false);
    material->set_high_level_program(program.get());
    material->set_shader_source_moved(source);
    if (program.get() == nullptr) {
        return;
    }
    engine::FilePath const directory{};
    auto const shader = engine::create_material_shader(job, material.get(), directory, nullptr, &program_flags.value, 0);
    volume->build_frustum(&shader, inside);
}

void ParkLoadedListener::create_god_ray_shaders(JobState& job) {
    if (occlusion_map_shader != nullptr && god_ray_shaders[0] != nullptr && god_ray_shaders[1] != nullptr) {
        return;
    }
    std::string include_text;
    {
        engine::FilePath const path("base:data/shaders/posteffects/godrays.h");
        if (!engine::load_text_file(job, path, include_text, true)) {
            return;
        }
    }
    include_text.push_back('\n');
    std::string quality_defines;
    quality_defines.assign(quality_define(settings()->light_shaft_quality));
    auto* const renderer = engine::Renderer::instance();
    auto step = job.begin_progress_step(3);
    step.set(1, nullptr);
    {
        auto program = engine::HighLevelShaderDescription::create_stage_only(quality_defines, quality_defines);
        auto& high_level = *program.get();
        declare_god_ray_program(high_level, "depthTex");
        high_level.set_stage_text(engine::ShaderStage::vertex, &include_text);
        high_level.set_stage_text(engine::ShaderStage::pixel, &include_text);
        {
            std::string vertex_code("  genVertexVS(a_position, svPosition, texcoordIn, tc0);\n");
            high_level.set_vertex_code(&vertex_code);
        }
        {
            std::string pixel_code("  col = genPixelOcclusionMapPS(tc0, lightPositionTC.xy, lightPositionTC.zw, params.xyz, depthTex);\n");
            high_level.set_pixel_code(&pixel_code, "col", false);
        }
        engine::ShaderSource source;
        source.text.append("nl3drenderprogram.1.0\n{\n  float3 array0 = pos;\n  float2 array1 = texcoord0;\n  startPass(\"postFXPass\", attrib0=array0, attrib1=array1)\n  {\n    depthFunc(always);\n    noDepthWrite();\n    bindHighLevelShaders();\n    setHighLevelUniform(\"User0\", \"lightPositionTC\", \"PSStates\");\n    setHighLevelUniform(\"User1\", \"params\", \"PSStates\");\n");
        source.text.append(renderer->get_boolean(engine::RendererBoolean::separate_sampler_registers) ? "    setSampler(\"PointAndClampSampler\", point, clamp);\n    startTex();\n      useTexReg(\"depthTex\");\n      bindMapTex(globalTex(\"globalEyeDepthTex\"));\n      noSamplerFromTex();\n"
                                                                                           : "    startTex();\n      useTexReg(\"depthTex\");\n      bindMapTex(globalTex(\"globalEyeDepthTex\"));\n");
        source.text.append("  }\n}\n");
        occlusion_map_shader = program->compile_shader(job, source);
    }
    for (std::size_t index = 0; index < god_ray_shaders.size(); ++index) {
        auto const forward_pass = index != 0;
        step.set(1, nullptr);
        auto program = engine::HighLevelShaderDescription::create_stage_only(quality_defines, quality_defines);
        auto& high_level = *program.get();
        declare_god_ray_program(high_level, "occlusionTex");
        high_level.set_stage_text(engine::ShaderStage::vertex, &include_text);
        high_level.set_stage_text(engine::ShaderStage::pixel, &include_text);
        {
            std::string vertex_code("  genVertexVS(a_position, svPosition, texcoordIn, tc0);\n");
            high_level.set_vertex_code(&vertex_code);
        }
        {
            std::string pixel_code("  col = genPixelPS(tc0, lightPositionTC.xy, lightPositionTC.zw, params.w, occlusionTex);\n");
            high_level.set_pixel_code(&pixel_code, "col", false);
        }
        engine::ShaderSource source;
        source.text.append("nl3drenderprogram.1.0\n{\n  float3 array0 = pos;\n  float2 array1 = texcoord0;\n");
        source.text.append(forward_pass ? "  startPass(\"forwardPass\", attrib0=array0, attrib1=array1)\n" : "  startPass(\"postFXPass\", attrib0=array0, attrib1=array1)\n");
        source.text.append("  {\n    depthFunc(always);\n    noDepthWrite();\n");
        if (forward_pass) {
            source.text.append("    blendFuncAdd();\n");
            source.text.append("    stencilTest\n    {\n      stencilOp(keep, keep, keep);\n      stencilFunc(equal, 0, 255);\n    }\n");
        }
        source.text.append("    bindHighLevelShaders();\n    setHighLevelUniform(\"User0\", \"lightPositionTC\", \"PSStates\");\n    setHighLevelUniform(\"User1\", \"params\", \"PSStates\");\n");
        if (renderer->get_boolean(engine::RendererBoolean::separate_sampler_registers)) {
            source.text.append("    setSampler(\"LinearAndClampSampler\", linear, clamp);\n");
            source.text.append("    startTex();\n");
            source.text.append("      useTexReg(\"occlusionTex\");\n");
            source.text.append("      bindMapTex(user0);\n");
            source.text.append("      noSamplerFromTex();\n");
        } else {
            source.text.append("    startTex();\n");
            source.text.append("      useTexReg(\"occlusionTex\");\n");
            source.text.append("      bindMapTex(user0);\n");
        }
        source.text.append("  }\n}\n");
        god_ray_shaders[index] = program->compile_shader(job, source);
    }
}

}
