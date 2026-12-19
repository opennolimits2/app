#include "engine/high_level_shader_description.hpp"

#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/material_shader.hpp"
#include "engine/numbered_source.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_static_flags.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/shader_preprocessor.hpp"
#include "engine/string_tools.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace engine {

namespace {

constexpr std::uint16_t invariant_position_flags = 0xb;
constexpr std::size_t FORMAT_BUFFER_SIZE = 0x100;
constexpr std::array<char const*, 6> TEXTURE_DECLARATIONS = {
    "sampler2D ", "Texture2D ", "Texture2D ", "uniform sampler2D ", "uniform sampler2D ", "uniform sampler2D ",
};
constexpr std::array<char const*, 6> SHADOW_TEXTURE_DECLARATIONS = {
    "sampler2D ", "Texture2D ", "Texture2D ", "uniform sampler2DShadow ", "uniform sampler2DShadow ", "uniform sampler2DShadow ",
};
constexpr std::array<char const*, 3> GLSL_VARIABLE_TYPES = {"float ", "vec2 ", "vec3 "};
constexpr std::array<char const*, 3> HLSL_VARIABLE_TYPES = {"float ", "float2 ", "float3 "};

std::uint32_t language_value(HighLevelShaderLanguage language) {
    return static_cast<std::uint32_t>(language);
}

bool is_glsl(HighLevelShaderLanguage language) {
    return language_value(language) - 5 < 4;
}

bool is_hlsl_4(HighLevelShaderLanguage language) {
    return language_value(language) - 3 < 2;
}

bool is_hlsl(HighLevelShaderLanguage language) {
    return language_value(language) - 2 < 3;
}

template <typename Value>
void append_formatted(std::string& text, char const* format, Value value) {
    std::array<char, FORMAT_BUFFER_SIZE> buffer{};
    std::snprintf(buffer.data(), buffer.size(), format, value);
    text.append(buffer.data());
}

void append_array_size(std::string& text, std::int32_t array_size) {
    if (array_size != -1) {
        append_formatted(text, "[%d]", array_size);
    }
}

}

char const* HighLevelShaderStage::language_table_entry(std::array<char const*, 6> const& table, HighLevelShaderLanguage language) {
    auto const index = language_value(language) - 2;
    if (index >= table.size()) {
        throw_runtime_exception("unknown shader format");
    }
    return table[index];
}

void HighLevelShaderDescriptionContent::append_glsl_pixel_interface(std::string& text, HighLevelShaderStage const& stage,
                                                                    HighLevelShaderLanguage language) const {
    auto const vulkan = language == HighLevelShaderLanguage::glsl_4_50;
    if (!varyings.empty()) {
        for (auto varying = varyings.begin() + 1; varying != varyings.end(); ++varying) {
            if (vulkan) {
                append_formatted(text, "layout(location = %d) ", static_cast<std::int32_t>(varying - varyings.begin() - 1));
            }
            text.append("in ");
            text.append(variable_type(GLSL_VARIABLE_TYPES, "vec4 ", varying->component_count));
            text.append(varying->name);
            append_array_size(text, varying->array_size);
            text.append(";\n");
        }
    }
    if (vulkan) {
        text.append("layout(location = 0) ");
    }
    text.append("out vec4 ");
    text.append(stage.output_name);
    text.append(";\n");
    text.append("void main() {\n");
    if (!stage.position_from_fragment_coordinate) {
        return;
    }
    if (!varyings.empty()) {
        text.append("  vec4 ");
        text.append(varyings.front().name);
    }
    text.append(" = gl_FragCoord;\n");
}

void HighLevelShaderStage::append_texture_declarations(std::string& output, HighLevelShaderLanguage language) const {
    if (language == HighLevelShaderLanguage::glsl_4_50) {
        std::int32_t binding = 0;
        for (auto const& texture : textures) {
            append_formatted(output, "layout(set = 1, binding = %d) ", binding);
            switch (texture.type) {
            case HighLevelTextureType::shadow:
                output.append("uniform sampler2DShadow ");
                break;
            case HighLevelTextureType::multisampled:
                output.append("uniform sampler2DMS ");
                break;
            default:
                output.append("uniform sampler2D ");
                break;
            }
            output.append(texture.name);
            output.append(";\n");
            ++binding;
        }
        return;
    }
    for (auto const& texture : textures) {
        char const* declaration = nullptr;
        switch (texture.type) {
        case HighLevelTextureType::shadow:
            declaration = language_table_entry(SHADOW_TEXTURE_DECLARATIONS, language);
            break;
        case HighLevelTextureType::multisampled:
            if (is_glsl(language)) {
                declaration = "uniform sampler2DMS ";
            } else if (is_hlsl_4(language)) {
                declaration = "Texture2DMS<float4> ";
            } else {
                if (language != HighLevelShaderLanguage::hlsl_3_0) {
                    throw_runtime_exception("unknown shader format");
                }
                log_warning("Tex2DMS not supported in this shader format\n");
                declaration = "sampler2D ";
            }
            break;
        case HighLevelTextureType::two_dimensional:
            declaration = language_table_entry(TEXTURE_DECLARATIONS, language);
            break;
        default:
            continue;
        }
        output.append(declaration);
        output.append(texture.name);
        output.append(";\n");
    }
}

void HighLevelShaderStage::append_constant_buffers(std::string& output, HighLevelShaderLanguage language, ShaderStage stage) const {
    if (constant_buffers.empty()) {
        return;
    }
    if (language == HighLevelShaderLanguage::glsl_4_50) {
        for (auto const& buffer : constant_buffers) {
            append_formatted(output, "layout(set = 0, binding = %d, std140) uniform ", stage == ShaderStage::pixel ? 2 : 1);
            output.append(buffer.name);
            output.append(" {\n");
            for (auto const& uniform : buffer.uniforms) {
                output.append("  vec4 ");
                output.append(uniform.name);
                append_array_size(output, uniform.array_size);
                output.append(";\n");
            }
            output.append("};\n");
        }
        return;
    }
    if (language_value(language) - 2 > 5) {
        throw_runtime_exception("unknown shader format");
    }
    char const* declaration = "float4 ";
    if (is_glsl(language)) {
        declaration = "uniform vec4 ";
    } else if (is_hlsl_4(language)) {
        declaration = "  float4 ";
    }
    for (auto const& buffer : constant_buffers) {
        if (is_hlsl_4(language)) {
            output.append("cbuffer ");
            output.append(buffer.name);
            output.append(" : register(b1)\n");
            output.append("{\n");
        }
        for (auto const& uniform : buffer.uniforms) {
            output.append(declaration);
            output.append(uniform.name);
            append_array_size(output, uniform.array_size);
            output.append(";\n");
        }
        if (is_hlsl_4(language)) {
            output.append("};\n");
        }
    }
}

void HighLevelShaderStage::append_header_defines(std::string& output, HighLevelShaderLanguage language) const {
    if (is_glsl(language) && defines_hlsl_vector_types) {
        output.append("#ifndef float2\n");
        output.append("#define float2 vec2\n");
        output.append("#endif\n");
        output.append("#ifndef float3\n");
        output.append("#define float3 vec3\n");
        output.append("#endif\n");
        output.append("#ifndef float4\n");
        output.append("#define float4 vec4\n");
        output.append("#endif\n");
    }
    if (requests_native_viewport_top_down && RendererStaticFlags::instance().texture_origin_upper_left) {
        output.append("#ifndef NL3D_NATIVE_VIEWPORT_TOP_DOWN\n");
        output.append("#define NL3D_NATIVE_VIEWPORT_TOP_DOWN\n");
        output.append("#endif\n");
    }
    for (auto const& define : defines) {
        output.append("#define ");
        output.append(define);
        output.append("\n");
    }
}

void HighLevelShaderDescriptionContent::append_hlsl_vertex_signature(std::string& text, char const* position_semantic) const {
    text.append("void ");
    text.append("mainVS");
    text.push_back('(');
    std::uint64_t index = 0;
    for (auto const& attribute : attributes) {
        if (index != 0) {
            text.append(", ");
        }
        text.append(variable_type(HLSL_VARIABLE_TYPES, "float4 ", attribute.component_count));
        text.append(attribute.name);
        text.append(" : ");
        if (index == 0) {
            text.append("POSITION");
        } else {
            append_formatted(text, "TEXCOORD%d", static_cast<std::int32_t>(index - 1));
        }
        ++index;
    }
    std::uint64_t varying_index = 0;
    for (auto const& varying : varyings) {
        if (varying_index != 0 || !attributes.empty()) {
            text.append(", ");
        }
        text.append("out ");
        text.append(variable_type(HLSL_VARIABLE_TYPES, "float4 ", varying.component_count));
        text.append(varying.name);
        append_array_size(text, varying.array_size);
        text.append(" : ");
        if (varying_index == 0) {
            text.append(position_semantic);
        } else {
            append_formatted(text, "TEXCOORD%d", static_cast<std::int32_t>(varying_index - 1));
        }
        ++varying_index;
    }
    text.append(") {\n");
}

void HighLevelShaderDescriptionContent::append_glsl_vertex_interface(std::string& text, HighLevelShaderStage const& stage,
                                                                     HighLevelShaderLanguage language) const {
    auto const vulkan = language == HighLevelShaderLanguage::glsl_4_50;
    if (INVARIANT_POSITION &&!varyings.empty() && (stage.flags & invariant_position_flags) != 0) {
        text.append("invariant gl_Position;\n");
    }
    std::int32_t location = 0;
    for (auto const& attribute : attributes) {
        if (vulkan) {
            append_formatted(text, "layout(location = %d) ", location);
        }
        ++location;
        text.append("in ");
        text.append(variable_type(GLSL_VARIABLE_TYPES, "vec4 ", attribute.component_count));
        text.append(attribute.name);
        text.append(";\n");
    }
    if (!varyings.empty()) {
        for (auto varying = varyings.begin() + 1; varying != varyings.end(); ++varying) {
            if (vulkan) {
                append_formatted(text, "layout(location = %d) ", static_cast<std::int32_t>(varying - varyings.begin() - 1));
            }
            text.append("out ");
            text.append(variable_type(GLSL_VARIABLE_TYPES, "vec4 ", varying->component_count));
            text.append(varying->name);
            append_array_size(text, varying->array_size);
            text.append(";\n");
        }
    }
    text.append("void main() {\n");
    if (varyings.empty()) {
        return;
    }
    text.append("  vec4 ");
    text.append(varyings.front().name);
    text.append(";\n");
}

void HighLevelShaderDescriptionContent::append_hlsl_pixel_signature(std::string& text) const {
    text.append("float4 ");
    text.append("mainPS");
    text.push_back('(');
    std::uint64_t index = 0;
    for (auto const& varying : varyings) {
        if (index != 0) {
            text.push_back(',');
        }
        text.append(variable_type(HLSL_VARIABLE_TYPES, "float4 ", varying.component_count));
        text.append(varying.name);
        append_array_size(text, varying.array_size);
        if (index == 0) {
            text.append(" : SV_POSITION");
        } else {
            text.append(" : TEXCOORD");
            append_formatted(text, "%d", static_cast<std::int32_t>(index - 1));
        }
        ++index;
    }
}

void HighLevelShaderDescriptionContent::append_vertex_main(std::string& text, HighLevelShaderStage const& stage, HighLevelShaderLanguage language) const {
    text.append(stage.text);
    ensure_trailing_newline(text, false);
    if (is_glsl(language)) {
        append_glsl_vertex_interface(text, stage, language);
    } else if (is_hlsl_4(language)) {
        append_hlsl_vertex_signature(text, "SV_POSITION");
    } else if (language == HighLevelShaderLanguage::hlsl_3_0) {
        append_hlsl_vertex_signature(text, "POSITION");
    } else {
        throw_runtime_exception("unknown shader format");
    }
    text.append(stage.code);
    if (!is_hlsl(language)) {
        if (!is_glsl(language)) {
            throw_runtime_exception("unknown shader format");
        }
        if (!varyings.empty()) {
            text.append("  gl_Position = ");
            text.append(varyings.front().name);
            text.append(";\n");
        }
    }
    text.append("}\n");
}

void HighLevelShaderDescriptionContent::append_pixel_main(std::string& text, HighLevelShaderStage const& stage, HighLevelShaderLanguage language) const {
    text.append(stage.text);
    ensure_trailing_newline(text, false);
    if (is_glsl(language)) {
        append_glsl_pixel_interface(text, stage, language);
    } else {
        if (is_hlsl_4(language)) {
            append_hlsl_pixel_signature(text);
            text.append(") : SV_TARGET {\n");
        } else if (language == HighLevelShaderLanguage::hlsl_3_0) {
            append_hlsl_pixel_signature(text);
            text.append(") : COLOR {\n");
        } else {
            throw_runtime_exception("unknown shader format");
        }
        text.append("  float4 ");
        text.append(stage.output_name);
        text.append(";\n");
    }
    text.append(stage.code);
    if (!is_glsl(language)) {
        if (!is_hlsl(language)) {
            throw_runtime_exception("unknown shader format");
        }
        text.append("  return ");
        text.append(stage.output_name);
        text.append(";\n");
    }
    text.append("}\n");
}

bool HighLevelShaderDescription::preprocess_stage(JobState& job, HighLevelShaderLanguage language, ShaderPreprocessor& preprocessor, std::string& text) const {
    auto const omits_line_directives = is_glsl(language);
    preprocessor.reset();
    preprocessor.set_omit_line_directives(omits_line_directives);
    preprocessor.set_high_level_shader(true);
    if (preprocessor.process(text, text, content->path)) {
        return true;
    }
    job.add_error(preprocessor.error_text().c_str());
    log_source_dump(text);
    return false;
}

void log_source_dump(std::string const& text) {
    auto const options = ListingOption{};
    auto const numbered = numbered_source(text.c_str(), &options);
    log_detail("Dump...\n%s\n...Dump\n", numbered.c_str());
}

}
