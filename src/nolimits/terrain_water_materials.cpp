#include "nolimits/terrain.hpp"

#include "nolimits/background_recreation.hpp"

#include "engine/engine_textures.hpp"
#include "engine/job_state.hpp"
#include "engine/locale_scope.hpp"
#include "engine/shader_source.hpp"
#include "engine/material.hpp"
#include "engine/material_shader.hpp"
#include "engine/engine_option.hpp"
#include "engine/projection.hpp"
#include "engine/render_targets.hpp"
#include "engine/text_format.hpp"
#include "nolimits/water_texture_settings.hpp"
#include "engine/file_path.hpp"
#include "engine/scalar_math.hpp"

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>

namespace nolimits {
namespace {
constexpr engine::TextureFlag bump_texture_flags = engine::TextureFlag::no_compress | engine::TextureFlag::mipmaps;
constexpr engine::TextureFlag diffuse_texture_flags =
    engine::TextureFlag::srgb | engine::TextureFlag::srgb_scaling | engine::TextureFlag::no_compress | engine::TextureFlag::mipmaps;

constexpr float WIND_SPREAD = 30.0f;
constexpr float BUMP_DIRECTION_WEIGHT = 0.3f;
constexpr float DIFFUSE_DIRECTION_WEIGHT = -0.5f;
constexpr std::uint32_t DEPTH_SORT_VALUE = 3;

void append_vector_definition(std::string& text, std::string& definition, char const* format, float first, float second, float third, float fourth) {
    engine::format_text(definition, format, static_cast<double>(first), static_cast<double>(second), static_cast<double>(third),
                      static_cast<double>(fourth));
    text.append(definition);
}

void append_vector_definition(std::string& text, char const* format, float first, float second, float third, float fourth) {
    std::string definition;
    append_vector_definition(text, definition, format, first, second, third, fourth);
}

void append_number_definition(std::string& text, char const* format, double value) {
    std::string definition;
    engine::format_text(definition, format, value);
    text.append(definition);
}

struct BumpVectors {
    std::array<float, 4> scale;
    std::array<float, 4> direction;
};

BumpVectors bump_vectors(WaterTextureSettings const& settings, float wind_azimuth) {
    auto const bump_scale = settings.bump_repeats;
    auto const second_bump_scale = bump_scale * 0.7173f;
    BumpVectors vectors;
    vectors.scale = {bump_scale, bump_scale, second_bump_scale, second_bump_scale};
    if (settings.wave_strength == 0.0f) {
        vectors.direction = {0.0f, 0.0f, 0.0f, 0.0f};
        return vectors;
    }
    auto const turned = wind_azimuth + 180.0f;
    auto const lower = turned + -WIND_SPREAD;
    auto const upper = turned + WIND_SPREAD;
    auto const upper_angle_sine = std::sin(engine::radians(upper));
    auto const upper_angle_cosine = std::cos(engine::radians(upper));
    auto const lower_angle_sine = std::sin(engine::radians(lower));
    auto const lower_angle_cosine = std::cos(engine::radians(lower));
    auto const upper_weight = bump_scale * BUMP_DIRECTION_WEIGHT;
    auto const lower_weight = second_bump_scale * BUMP_DIRECTION_WEIGHT;
    vectors.direction = {-upper_angle_sine * upper_weight, upper_angle_cosine * upper_weight, -lower_angle_sine * lower_weight,
                         lower_angle_cosine * lower_weight};
    return vectors;
}

void append_diffuse_definition(std::string& text, WaterTextureSettings const& settings) {
    auto const first = settings.wave_strength;
    auto const second = settings.diffuse_repeats;
    append_vector_definition(text, "   define_vp(\"DIFFUSETEX_SCALE_AND_DIR\", \"{%g,%g,%g,%g}\");\n", second, -second, first * second,
                             first * DIFFUSE_DIRECTION_WEIGHT * second);
}

void append_bump_definitions(std::string& text, BumpVectors const& vectors) {
    append_vector_definition(text, "   define_vp(\"BUMPTEX_SCALE\", \"{%g,%g,%g,%g}\");\n", vectors.scale[0], vectors.scale[1], vectors.scale[2],
                             vectors.scale[3]);
    append_vector_definition(text, "   define_vp(\"BUMPTEX_DIR\", \"{%g,%g,%g,%g}\");\n", vectors.direction[0], vectors.direction[1],
                             vectors.direction[2], vectors.direction[3]);
}

void append_shared_diffuse_definition(std::string& text, std::string& definition, WaterTextureSettings const& settings) {
    auto const first = settings.wave_strength;
    auto const second = settings.diffuse_repeats;
    append_vector_definition(text, definition, "   define_vp(\"DIFFUSETEX_SCALE_AND_DIR\", \"{%g,%g,%g,%g}\");\n", second, -second, first * second,
                             first * DIFFUSE_DIRECTION_WEIGHT * second);
}

void append_shared_bump_definitions(std::string& text, std::string& definition, BumpVectors const& vectors) {
    append_vector_definition(text, definition, "   define_vp(\"BUMPTEX_SCALE\", \"{%g,%g,%g,%g}\");\n", vectors.scale[0], vectors.scale[1],
                             vectors.scale[2], vectors.scale[3]);
    append_vector_definition(text, definition, "   define_vp(\"BUMPTEX_DIR\", \"{%g,%g,%g,%g}\");\n", vectors.direction[0], vectors.direction[1],
                             vectors.direction[2], vectors.direction[3]);
}

void append_cutout_definitions(std::string& text) {
    text.append("    define_vp(\"PP_NOLIMITS_IMPROVED_WATER_CUTOUT\");\n");
    text.append("    define_fp(\"PP_NOLIMITS_IMPROVED_WATER_CUTOUT\");\n");
    if (engine::texture_origin_upper_left()) {
        text.append("    define_fp(\"NATIVE_VIEWPORT_TOP_DOWN\");\n");
    }
}

void append_wave_definitions(std::string& text, float wave_scale, float wave_inverse) {
    append_vector_definition(text, "   define_vp(\"WAVEHEIGHT\", \"{%g,%g,%g,%g}\");\n", wave_scale * 0.434f, wave_scale * 0.347f,
                             wave_scale * 0.159f, wave_scale * 0.0434f);
    append_vector_definition(text, "   define_vp(\"WAVEDIRX\", \"{%g,%g,%g,%g}\");\n", wave_inverse * 0.01242f, wave_inverse * 0.0207f,
                             wave_inverse * 0.0276f, wave_inverse * 0.05382f);
    append_vector_definition(text, "   define_vp(\"WAVEDIRY\", \"{%g,%g,%g,%g}\");\n", wave_inverse * 0.01242f, wave_inverse * -0.01794f,
                             wave_inverse * 0.02622f, wave_inverse * -0.04968f);
    std::string speed;
    engine::format_text(speed, "   define_vp(\"WAVESPEED\", \"{%g,%g,%g,%g}\");\n", std::bit_cast<double>(0x3fd999999999999aull),
                      std::bit_cast<double>(0x3fd3333333333333ull), std::bit_cast<double>(0x3fe999999999999aull),
                      std::bit_cast<double>(0x3fe999999999999aull));
    text.append(speed);
    text.append("    setVertexProgramEnvState(\"time\", 2);\n");
    text.append("    setVertexProgramEnvParamsFromQueueParams(2);\n");
}

void append_depth_pass(std::string& text) {
    text.append("  startPass(\"depthTexturePass\", attrib0=array0)\n");
    text.append("  {\n");
    text.append("    depthFunc(LESS);\n");
}

void append_deferred_buffers(std::string& text, bool motion_vectors) {
    engine::append_formatted_text(text, "    define_fp(\"DEFERRED_NORMAL_BUF\", \"%d\");\n", 2);
    engine::append_formatted_text(text, "    define_fp(\"DEFERRED_SPECULAR_BUF\", \"%d\");\n", 3);
    engine::append_formatted_text(text, "    define_fp(\"DEFERRED_DIFAMB_BUF\", \"%d\");\n", 0);
    engine::append_formatted_text(text, "    define_fp(\"DEFERRED_EMISSION_BUF\", \"%d\");\n", 1);
    if (motion_vectors) {
        engine::append_formatted_text(text, "    define_fp(\"DEFERRED_MOTIONVEC_BUF\", \"%d\");\n", 4);
    }
    engine::append_formatted_text(text, "    setNumColorBuffers(%d);\n", motion_vectors ? 5 : 4);
    text.append("      noDepthWrite();\n");
}

void append_deferred_pass(std::string& text, WaterTextureSettings const& settings, BumpVectors const& vectors, bool motion_vectors) {
    append_deferred_buffers(text, motion_vectors);
    append_number_definition(text, "   define_fp(\"GROUNDFOG_PARAMS\", \"{0,0,0,%g}\");\n",
                            static_cast<double>(settings.density) / 0x1.aa4499161cd47p-1);
    append_number_definition(text, "   define_fp(\"WATER_REFLECTION\", \"{%g,0,0,0}\");\n", static_cast<double>(settings.reflection));
    append_diffuse_definition(text, settings);
    append_bump_definitions(text, vectors);
    text.append("    define_fp(\"REFRACTION_DEPTH_MAP\");\n");
    if (engine::RenderOptions::instance().separate_emission) {
        text.append("    define_fp(\"SEPARATE_EMISSION\");\n");
    }
    text.append("    define_fp(\"DEFERRED_COMPRESSED_NORMALS\");\n");
    text.append("    define_fp(\"PP_NL3D_HYBRID_LIGHTING\");\n");
    engine::append_shader_program_binding(text, "      ", "base:data/shaders/water/water_best.nlvp", "base:data/shaders/water/water_best.nlfp");
    text.append("    setVertexProgramEnvState(\"refractionReflectionMatrixMVP\", 3);\n");
    text.append("    startTex();\n");
    text.append("    bindMapTex(tex0);\n");
    text.append("    nextTex();\n");
    text.append("    bindMapTex(tex1);\n");
    text.append("    nextTex();\n");
    text.append("    bindMapTex(globalTex(\"reflectiontex\"));\n");
    text.append("    nextTex();\n");
    text.append("    bindMapTex(globalTex(\"refractiontex\"));\n");
    text.append("    nextTex();\n");
    text.append("    bindMapTex(globalTex(\"refractiondepthtex\"));\n");
    text.append("    nextTex();\n");
    text.append("    bindMapTex(user0);\n");
}

void append_depth_texture_pass(std::string& text) {
    text.append("    define_vp(\"DEPTH_TEX_PASS\");\n");
    engine::append_shader_program_binding(text, "      ", "base:data/shaders/water/water_best.nlvp", "base:data/shaders/water/water_best_depthtex.nlfp");
    text.append("stencilTest\n");
    text.append("{\n");
    text.append("stencilOp(keep, keep, replace);\n");
    text.append("stencilFunc(always, 29, 255);\n");
    text.append("}\n");
    text.append("    startTex();\n");
    text.append("    bindMapTex(user0);\n");
}
}

std::shared_ptr<engine::Texture> load_water_bump_texture(engine::JobState& job, WaterTextureSettings const& settings) {
    if (settings.bump_texture.text.empty()) {
        return {};
    }
    auto flags = bump_texture_flags;
    if (settings.enabled) {
        return engine::load_bump_texture(job, settings.bump_texture, engine::BumpTextureOption::scaled, engine::PixelFormat::rgbx8, &flags,
                                         settings.height_map_scale);
    }
    return engine::load_texture(job, settings.bump_texture, engine::PixelFormat::rgba8, &flags, nullptr);
}

namespace {
void add_water_textures(engine::Material& material, engine::JobState& job, WaterTextureSettings const& settings) {
    material.add_extra_texture(load_water_bump_texture(job, settings));
    std::shared_ptr<engine::Texture> diffuse;
    if (!settings.diffuse_texture.text.empty()) {
        auto flags = diffuse_texture_flags;
        diffuse = engine::load_texture(job, settings.diffuse_texture, engine::PixelFormat::rgba8, &flags, nullptr);
    }
    material.add_extra_texture(std::move(diffuse));
}
}

engine::IntrusivePointer<engine::Material> Terrain::create_water_depth_material(engine::JobState& job, WaterTextureSettings const& settings, float wind_azimuth) {
    auto material = engine::Material::create();
    auto const motion_vectors = engine::motion_vectors_supported();
    engine::ShaderSource source;
    engine::ClassicLocaleScope locale;
    auto const wave_scale = settings.wave_strength * 0.23f;
    auto const inverse = 1.0f / wave_scale;
    auto const wave_inverse = wave_scale < 0x1p-22f ? 1.0f : inverse;
    source.text.assign("nl3drenderprogram.1.0\n");
    source.text.append("{\n");
    source.text.append("  float3 array0 = pos;\n");
    source.text.append("  sortvalue = ");
    source.text.append(std::to_string(DEPTH_SORT_VALUE));
    source.text.append(";\n");
    auto const vectors = bump_vectors(settings, wind_azimuth);
    for (auto depth_pass = false;; depth_pass = true) {
        if (depth_pass) {
            append_depth_pass(source.text);
        } else {
            source.text.append("  startPass(\"deferredPass\", attrib0=array0)\n");
            source.text.append("  {\n");
            source.text.append("    depthFunc(EQUAL);\n");
        }
        append_cutout_definitions(source.text);
        append_wave_definitions(source.text, wave_scale, wave_inverse);
        if (depth_pass) {
            append_depth_texture_pass(source.text);
        } else {
            append_deferred_pass(source.text, settings, vectors, motion_vectors);
        }
        source.text.append("  }\n");
        if (depth_pass) {
            break;
        }
    }
    source.text.append("}\n");
    add_water_textures(*material.get(), job, settings);
    material->set_shader_source_moved(source);
    return material;
}

engine::IntrusivePointer<engine::Material> Terrain::create_water_forward_material(engine::JobState& job, WaterTextureSettings const& settings,
                                                                                float wind_azimuth) {
    auto material = engine::Material::create();
    engine::ClassicLocaleScope locale;
    engine::ShaderSource source;
    source.text.assign("nl3drenderprogram.1.0\n{\n  float3 array0 = pos;\n  startPass(\"forwardPass\", attrib0=array0)\n  {\n");
    engine::append_shader_program_binding(source.text, "      ", "base:data/shaders/water/water_best_below.nlvp", "base:data/shaders/water/water_best_below.nlfp");
    source.text.append("    setVertexProgramEnvParamsFromQueueParams(2);\n");
    source.text.append("    setVertexProgramEnvState(\"refractionReflectionMatrixMVP\", 2);\n");
    source.text.append("    setVertexProgramEnvState(\"timeSinTime\", 6);\n");
    std::string definition;
    append_shared_bump_definitions(source.text, definition, bump_vectors(settings, wind_azimuth));
    append_shared_diffuse_definition(source.text, definition, settings);
    source.text.append("    setFragmentProgramEnvState(\"GroundFog_params\", 0);\n    setFragmentProgramEnvState(\"GroundFog_plane\", 1);\n");
    append_cutout_definitions(source.text);
    source.text.append("    startTex();\n    bindMapTex(globalTex(\"refractiontex\"));\n    nextTex();\n    bindMapTex(tex0);\n    nextTex();\n    bindMapTex(tex1);\n");
    source.text.append("    nextTex();\n    bindMapTex(user0);\n");
    source.text.append("  }\n}\n");
    add_water_textures(*material.get(), job, settings);
    material->set_shader_source_moved(source);
    return material;
}

namespace {
constexpr engine::TextureFlag background_texture_flags = engine::TextureFlag::srgb_scaling | engine::TextureFlag::mipmaps;
}

void apply_water_material(engine::JobState* job, engine::Material* material, WaterTextureSettings const* parameters) {
    engine::ClassicLocaleScope locale;
    std::string scratch;
    engine::ShaderSource source;
    std::shared_ptr<engine::Texture> texture;
    auto const motion_vectors = engine::motion_vectors_supported();
    if (!parameters->diffuse_texture.text.empty()) {
        auto flags = background_texture_flags;
        texture = engine::load_texture(*job, parameters->diffuse_texture, engine::PixelFormat::rgbx8, &flags, nullptr);
    }
    material->add_extra_texture(texture);
    source.text.assign("nl3drenderprogram.1.0\n");
    source.text.append("{\n");
    source.text.append("  float3 array0 = pos;\n");
    source.text.append("  sortvalue = ");
    source.text.append(std::to_string(DEPTH_SORT_VALUE));
    source.text.append(";\n");
    for (auto depth_pass : {true, false}) {
        if (depth_pass) {
            source.text.append("  startPass(\"depthTexturePass\", attrib0=array0)\n");
            source.text.append("  {\n");
            source.text.append("    depthFunc(LESS);\n");
            source.text.append("   define_fp(\"DEFERRED_DEPTH_TEXTURE\");\n");
            engine::append_shader_program_binding(source.text, "    ", "base:data/shaders/nl3d/hardware_depthtexsimple.nlvp",
                                                "base:data/shaders/nl3d/hardware_depthtexsimple.nlfp");
            source.text.append("stencilTest\n");
            source.text.append("{\n");
            source.text.append("stencilOp(keep, keep, replace);\n");
            source.text.append("stencilFunc(always, 21, 255);\n");
            source.text.append("}\n");
        } else {
            source.text.append("  startPass(\"deferredPass\", attrib0=array0)\n");
            source.text.append("  {\n");
            source.text.append("    depthFunc(EQUAL);\n");
            engine::append_formatted_text(source.text, "    define_fp(\"DEFERRED_NORMAL_BUF\", \"%d\");\n", 2);
            engine::append_formatted_text(source.text, "    define_fp(\"DEFERRED_SPECULAR_BUF\", \"%d\");\n", 3);
            engine::append_formatted_text(source.text, "    define_fp(\"DEFERRED_DIFAMB_BUF\", \"%d\");\n", 0);
            engine::append_formatted_text(source.text, "    define_fp(\"DEFERRED_EMISSION_BUF\", \"%d\");\n", 1);
            if (motion_vectors) {
                engine::append_formatted_text(source.text, "    define_fp(\"DEFERRED_MOTIONVEC_BUF\", \"%d\");\n", 4);
            }
            engine::append_formatted_text(source.text, "    setNumColorBuffers(%d);\n", motion_vectors ? 5 : 4);
            source.text.append("      noDepthWrite();\n");
            source.text.append("  define_fp(\"LINEAR_COLOR_SPACE\");\n");
            engine::format_text(scratch, "   define_vp(\"DIFFUSETEX_SCALE\", \"{%g,%g,0,0}\");\n", static_cast<double>(parameters->diffuse_repeats),
                              static_cast<double>(-parameters->diffuse_repeats));
            source.text.append(scratch);
            engine::format_text(scratch, "   define(\"WATER_REFLECTION\", \"{%g,0,0,0}\");\n", static_cast<double>(parameters->reflection));
            source.text.append(scratch);
            if (engine::RenderOptions::instance().separate_emission) {
                source.text.append("    define_fp(\"SEPARATE_EMISSION\");\n");
            }
            source.text.append("    define_fp(\"DEFERRED_COMPRESSED_NORMALS\");\n");
            engine::append_shader_program_binding(source.text, "      ", "base:data/shaders/background/bo_water_best.nlvp", "base:data/shaders/background/bo_water_best.nlfp");
            source.text.append("    setVertexProgramEnvState(\"refractionReflectionMatrixMVP\", 0);\n");
            source.text.append("    startTex();\n");
            source.text.append("    bindMapTex(globalTex(\"reflectiontex\"));\n");
            source.text.append("    nextTex();\n");
            source.text.append("    bindMapTex(tex0);\n");
        }
        source.text.append("  }\n");
    }
    source.text.append("}\n");
    material->set_shader_source_moved(source);
}
}

