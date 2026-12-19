#include "engine/dx11/hlsl_low_level_shader_program_code_generator.hpp"

#include "engine/allege.hpp"
#include "engine/high_level_shader_description.hpp"
#include "engine/locale_scope.hpp"
#include "engine/renderer.hpp"
#include "engine/text_format.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <utility>

namespace engine::dx11 {
using lowlevelshader::Instruction;
using lowlevelshader::LowLevelShaderProgram;
using lowlevelshader::Opcode;
using lowlevelshader::ProgramAttribute;
using lowlevelshader::ProgramAttributeBinding;
using lowlevelshader::ProgramOutputBinding;
using lowlevelshader::ProgramParameter;
using lowlevelshader::ProgramParameterBinding;
using lowlevelshader::ProgramType;
using lowlevelshader::Register;
using lowlevelshader::RegisterType;
using lowlevelshader::WriteMask;

template <typename... Values>
std::string HLSLLowLevelShaderProgramCodeGenerator::formatted(char const* format, Values... values) {
    std::array<char, 0x100> buffer{};
    std::snprintf(buffer.data(), buffer.size(), format, values...);
    return buffer.data();
}

bool HLSLLowLevelShaderProgramCodeGenerator::generate(std::int32_t max_color_attachments, LowLevelShaderProgram const& program, std::string& source,
                                                      ShaderReflection& reflection) {
    reset();
    source.clear();
    source.reserve(3000);
    auto const pixel_stage = program.type == ProgramType::fragment;
    auto const color_register_count = std::min(max_color_attachments, MAX_COLOR_REGISTERS);
    auto parameters = program.parameters;
    std::stable_sort(parameters.begin(), parameters.end(), [](ProgramParameter const& left, ProgramParameter const& right) {
        return left.binding < right.binding || (left.binding == right.binding && left.index < right.index);
    });
    if (program.type == ProgramType::vertex && !write_vertex_structures(program, source, reflection)) {
        return !has_error;
    }
    if (pixel_stage && !write_pixel_structures(program, color_register_count, source, reflection)) {
        return !has_error;
    }
    source.append("\n");
    if (!write_state_buffer(parameters, source, reflection)) {
        return !has_error;
    }
    if (std::any_of(parameters.begin(), parameters.end(), [](ProgramParameter const& parameter) { return is_env_binding(parameter.binding); })) {
        write_env_buffer(parameters, pixel_stage, source, reflection);
    }
    write_samplers(program, source, reflection);
    write_constants(program, source);
    write_main(program, source);
    if ((program.options & DUMP_SOURCE_OPTION) != 0) {
        log_source_dump(source);
    }
    return !has_error;
}

void HLSLLowLevelShaderProgramCodeGenerator::reset() {
    clear_error();
    variables.clear();
    texture_names.clear();
    declared_names.clear();
}

bool HLSLLowLevelShaderProgramCodeGenerator::is_declared(std::string const& name) const {
    return std::find(declared_names.begin(), declared_names.end(), name) != declared_names.end();
}

void HLSLLowLevelShaderProgramCodeGenerator::declare_name(std::string const& name) {
    if (!is_declared(name)) {
        declared_names.push_back(name);
    }
}

void HLSLLowLevelShaderProgramCodeGenerator::add_variable(std::string const& key, HLSLVariable variable) {
    variables.try_emplace(key, std::move(variable));
}

void HLSLLowLevelShaderProgramCodeGenerator::add_plain_variable(std::string const& key, std::string const& name) {
    add_variable(key, {.name = name, .component_count = 4, .element_count = 1});
}

HLSLVariable const* HLSLLowLevelShaderProgramCodeGenerator::find_variable(std::string const& identifier) const {
    auto const found = variables.find(identifier);
    return found == variables.end() ? nullptr : &found->second;
}

std::string const* HLSLLowLevelShaderProgramCodeGenerator::find_texture_name(std::string const& identifier) const {
    auto const found = texture_names.find(identifier);
    return found == texture_names.end() ? nullptr : &found->second;
}

bool HLSLLowLevelShaderProgramCodeGenerator::write_vertex_structures(LowLevelShaderProgram const& program, std::string& source,
                                                                     ShaderReflection& reflection) {
    for (auto const& attribute : program.attributes) {
        if (attribute.binding != ProgramAttributeBinding::vertex_attribute) {
            auto const fragment_binding = attribute.binding >= ProgramAttributeBinding::fragment_primary_color &&
                                          attribute.binding <= ProgramAttributeBinding::fragment_position;
            report_error_message(fragment_binding ? "Not supported input attribute" : "Unknown or unimplemented attribute");
            return false;
        }
        if (attribute.index == -1) {
            report_error_message("Vertex attribute with invalid index");
            return false;
        }
        auto const index = static_cast<std::uint32_t>(attribute.index);
        auto const name = formatted("input.vAttrib%u", index);
        if (!is_declared(name)) {
            declared_names.push_back(name);
            ASSERT(index < Renderer::MAX_VERTEX_ATTRIB_ARRAYS);
            reflection.vertex_attribute_mask |= 1u << index;
        }
        add_plain_variable(attribute.name, name);
    }
    source.append("struct VertexInputType\n{\n");
    for (std::uint32_t index = 0; index < Renderer::MAX_VERTEX_ATTRIB_ARRAYS; ++index) {
        if ((reflection.vertex_attribute_mask >> index & 1) == 0) {
            continue;
        }
        if (index == 0) {
            source.append("  float4 vAttrib0 : POSITION;\n");
            continue;
        }
        source.append(formatted("  float4 vAttrib%u : TEXCOORD%u;\n", index, index - 1));
    }
    source.append("};\n\n");
    for (auto const& output : program.outputs) {
        switch (output.binding) {
        case ProgramOutputBinding::position:
            add_plain_variable(output.name, "output.vfPos");
            reflection.vertex_output_mask |= 1;
            break;
        case ProgramOutputBinding::texture_coordinate: {
            if (output.index == -1) {
                report_error_message("Texcoord attribute with invalid index");
                return false;
            }
            auto const index = static_cast<std::uint32_t>(output.index);
            auto const name = formatted("output.vfTC%u", index);
            declare_name(name);
            add_plain_variable(output.name, name);
            reflection.vertex_output_mask |= 1u << ((index + 3) & 0x1f);
            break;
        }
        case ProgramOutputBinding::color:
            if (output.index == 0) {
                declare_name("output.vfCol0");
                reflection.vertex_output_mask |= 1u << 1;
                add_plain_variable(output.name, "output.vfCol0");
                break;
            }
            if (output.index != 1) {
                report_error_message("Unexpected color output register index");
                return false;
            }
            declare_name("output.vfCol1");
            reflection.vertex_output_mask |= 1u << 2;
            add_plain_variable(output.name, "output.vfCol1");
            break;
        case ProgramOutputBinding::depth:
            report_error("Internal error: unsupported vertex output: %d", static_cast<std::int32_t>(output.binding));
            return false;
        default:
            report_error("Internal error: unknown output: %d", static_cast<std::int32_t>(output.binding));
            return false;
        }
    }
    source.append("// ");
    source.append(program.source_path);
    source.append("\n");
    source.append("struct PixelInputType\n{\n");
    reflection.vertex_output_mask |= LINKED_VERTEX_OUTPUTS;
    for (std::uint32_t slot = 0; slot < INTERPOLATOR_SLOTS; ++slot) {
        if ((reflection.vertex_output_mask >> slot & 1) == 0) {
            continue;
        }
        source.append("  ");
        write_pixel_input_member(slot, source);
    }
    source.append("};\n");
    return true;
}

void HLSLLowLevelShaderProgramCodeGenerator::write_pixel_input_member(std::uint32_t slot, std::string& source) {
    if (slot == 0) {
        source.append("float4 vfPos : SV_POSITION;\n");
        return;
    }
    if (slot == 1) {
        source.append("float4 vfCol0 : TEXCOORD0;\n");
        return;
    }
    if (slot == 2) {
        source.append("float4 vfCol1 : TEXCOORD1;\n");
        return;
    }
    source.append(formatted("float4 vfTC%u : TEXCOORD%u;\n", slot - 3, slot - 1));
}

void HLSLLowLevelShaderProgramCodeGenerator::add_pixel_input(ProgramAttribute const& attribute, std::string const& name, std::uint32_t slot_bit,
                                                             ShaderReflection& reflection) {
    declare_name(name);
    add_plain_variable(attribute.name, name);
    reflection.pixel_input_mask |= slot_bit;
    if (attribute.no_perspective) {
        reflection.no_perspective_mask |= slot_bit;
    }
    if (attribute.centroid) {
        reflection.centroid_mask |= slot_bit;
    }
}

bool HLSLLowLevelShaderProgramCodeGenerator::write_pixel_structures(LowLevelShaderProgram const& program, std::int32_t color_register_count,
                                                                    std::string& source, ShaderReflection& reflection) {
    auto uses_sample_index = false;
    for (auto const& instruction : program.instructions) {
        if (instruction.opcode != Opcode::texel_fetch_multisample) {
            continue;
        }
        ASSERT(instruction.in_registers[2].type == RegisterType::ms_fetch);
        if (instruction.in_registers[2].index == -1) {
            uses_sample_index = true;
            break;
        }
    }
    for (auto const& attribute : program.attributes) {
        switch (attribute.binding) {
        case ProgramAttributeBinding::vertex_attribute:
            report_error_message("Unexpected attribute");
            break;
        case ProgramAttributeBinding::fragment_primary_color:
            add_pixel_input(attribute, "input.vfCol0", 1u << 1, reflection);
            break;
        case ProgramAttributeBinding::fragment_secondary_color:
            add_pixel_input(attribute, "input.vfCol1", 1u << 2, reflection);
            break;
        case ProgramAttributeBinding::fragment_texture_coordinate: {
            if (attribute.index == -1) {
                report_error_message("Texcoord attribute with invalid index");
                return false;
            }
            auto const index = static_cast<std::uint32_t>(attribute.index);
            add_pixel_input(attribute, formatted("input.vfTC%u", index), 1u << ((index + 3) & 0x1f), reflection);
            break;
        }
        case ProgramAttributeBinding::fragment_position:
            add_pixel_input(attribute, "input.vfPos", 1u, reflection);
            break;
        default:
            report_error_message("Unknown or unimplemented attribute");
            return false;
        }
    }
    reflection.pixel_input_mask |= LINKED_PIXEL_INPUTS;
    source.append("// ");
    source.append(program.source_path);
    source.append("\n");
    source.append("struct PixelInputType\n{\n");
    for (std::uint32_t slot = 0; slot < INTERPOLATOR_SLOTS; ++slot) {
        if ((reflection.pixel_input_mask >> slot & 1) == 0) {
            continue;
        }
        source.append("  ");
        if ((reflection.no_perspective_mask >> slot & 1) != 0) {
            source.append("noperspective ");
        }
        if ((reflection.centroid_mask >> slot & 1) != 0) {
            source.append("centroid ");
        }
        write_pixel_input_member(slot, source);
    }
    if (uses_sample_index) {
        source.append(" uint vfSampleIndex : SV_SampleIndex;\n");
    }
    source.append("};\n");
    for (auto const& output : program.outputs) {
        if (output.binding == ProgramOutputBinding::color) {
            if (output.index < 0 || output.index >= color_register_count) {
                report_error("Invalid color output register: %d", output.index);
                continue;
            }
            auto const name = formatted("output.color%d", output.index);
            declare_name(name);
            add_plain_variable(output.name, name);
            reflection.pixel_output_mask |= 1u << (static_cast<std::uint32_t>(output.index) & 0x1f);
            continue;
        }
        if (output.binding != ProgramOutputBinding::depth) {
            report_error("Internal error: unknown output: %d", static_cast<std::int32_t>(output.binding));
            return false;
        }
        declare_name("output.depth");
        add_plain_variable(output.name, "output.depth");
        reflection.pixel_output_mask |= DEPTH_OUTPUT_BIT;
    }
    source.append("struct PixelOutputType\n{\n");
    for (std::int32_t index = 0; index < color_register_count; ++index) {
        if ((reflection.pixel_output_mask >> index & 1) != 0) {
            source.append(formatted("  float4 color%d : SV_TARGET%d;\n", index, index));
        }
    }
    if ((reflection.pixel_output_mask & DEPTH_OUTPUT_BIT) != 0) {
        source.append("  float depth : SV_DEPTH;\n");
    }
    source.append("};\n");
    return true;
}

bool HLSLLowLevelShaderProgramCodeGenerator::is_env_binding(ProgramParameterBinding binding) {
    switch (binding) {
    case ProgramParameterBinding::program_env:
    case ProgramParameterBinding::matrix_model_view_projection:
    case ProgramParameterBinding::matrix_model_view:
    case ProgramParameterBinding::matrix_model_view_row:
    case ProgramParameterBinding::matrix_model_view_inverse:
    case ProgramParameterBinding::matrix_inverse_transpose:
    case ProgramParameterBinding::matrix_model_view_inverse_transpose_row:
    case ProgramParameterBinding::light_diffuse:
    case ProgramParameterBinding::light_ambient:
    case ProgramParameterBinding::ambient_mask:
    case ProgramParameterBinding::queue_lod_fade:
        return true;
    default:
        return false;
    }
}

void HLSLLowLevelShaderProgramCodeGenerator::add_state_parameter(ProgramParameter const& parameter, char const* name, std::int32_t vector_count,
                                                                 ShaderReflection& reflection) {
    add_variable(parameter.name, {.name = name, .component_count = 4, .element_count = vector_count});
    reflection.add_state_parameter_usage(true, parameter.binding, -1, vector_count);
}

bool HLSLLowLevelShaderProgramCodeGenerator::write_state_buffer(std::vector<ProgramParameter> const& parameters, std::string& source,
                                                                ShaderReflection& reflection) {
    auto uses_state_buffer = false;
    for (auto const& parameter : parameters) {
        if (is_env_binding(parameter.binding)) {
            continue;
        }
        switch (parameter.binding) {
        case ProgramParameterBinding::matrix_projection:
            add_state_parameter(parameter, "uStateProj", 4, reflection);
            break;
        case ProgramParameterBinding::matrix_view_projection:
            add_state_parameter(parameter, "uStateViewProj", 4, reflection);
            break;
        case ProgramParameterBinding::matrix_previous_frame_view_projection:
            add_state_parameter(parameter, "uStatePrevFrameViewProj", 4, reflection);
            break;
        case ProgramParameterBinding::matrix_view:
            add_state_parameter(parameter, "uStateView", 4, reflection);
            break;
        case ProgramParameterBinding::eye_to_world3:
            add_state_parameter(parameter, "uStateEyeToWorld3", 3, reflection);
            break;
        case ProgramParameterBinding::light_position:
            add_state_parameter(parameter, "uStateLightPosition", 1, reflection);
            break;
        case ProgramParameterBinding::material_color:
            add_state_parameter(parameter, "uStateMatColor", 1, reflection);
            break;
        case ProgramParameterBinding::material_workflow:
            add_state_parameter(parameter, "uStateMatWorkflow", 1, reflection);
            break;
        case ProgramParameterBinding::clip_plane:
            add_state_parameter(parameter, "uStateClipPlane", 1, reflection);
            break;
        case ProgramParameterBinding::ndc_to_window_coordinate_conversion:
            add_state_parameter(parameter, "uStateNDCToWincoord", 1, reflection);
            break;
        case ProgramParameterBinding::shadow_matrices:
            add_state_parameter(parameter, "uStateShadowMatrices", 12, reflection);
            break;
        case ProgramParameterBinding::shadow_current_light_matrix:
            add_state_parameter(parameter, "uStateShadowCurLightMatrix", 4, reflection);
            break;
        case ProgramParameterBinding::shadow_consts:
            add_state_parameter(parameter, "uStateShadowConsts", 2, reflection);
            break;
        case ProgramParameterBinding::shadow_hq_offsets:
            add_state_parameter(parameter, "uStateShadowHQOffsets", 4, reflection);
            break;
        case ProgramParameterBinding::shadow_current_light_hq_offsets:
            add_state_parameter(parameter, "uStateShadowCurLightHQOffsets", 4, reflection);
            break;
        case ProgramParameterBinding::view_world_position:
            add_state_parameter(parameter, "uStateViewWorldPos", 1, reflection);
            break;
        case ProgramParameterBinding::user_vector:
            add_variable(parameter.name,
                         {.name = "uStateUserGlobal", .component_count = 4, .element_count = parameter.count, .base_offset = parameter.index});
            reflection.add_state_parameter_usage(true, parameter.binding, parameter.index, parameter.count);
            break;
        default:
            report_error("Internal error: unknown param: %d", static_cast<std::int32_t>(parameter.binding));
            return false;
        }
        uses_state_buffer = true;
    }
    if (uses_state_buffer) {
        source.append("cbuffer StateBuffer : register(b0)\n"
                      "{\n"
                      "  float4 uStateShadowCurLightMatrix[4];\n"
                      "  float4 uStateShadowCurLightHQOffsets[4];\n"
                      "  float4 uStateMatWorkflow;\n"
                      "  float4 uStateMatColor;\n"
                      "  float4 uStateLightPosition;\n"
                      "  float4 uStateProj[4];\n"
                      "  float4 uStateViewProj[4];\n"
                      "  float4 uStateView[4];\n"
                      "  float4 uStatePrevFrameViewProj[4];\n"
                      "  float4 uStateEyeToWorld3[3];\n"
                      "  float4 uStateClipPlane;\n"
                      "  float4 uStateNDCToWincoord;\n"
                      "  float4 uStateViewWorldPos;\n"
                      "  float4 uStateShadowMatrices[12];\n"
                      "  float4 uStateShadowConsts[3];\n"
                      "  float4 uStateShadowHQOffsets[4];\n"
                      "  float4 uStateUserGlobal[32];\n"
                      "}\n");
        source.append("\n");
    }
    return true;
}

void HLSLLowLevelShaderProgramCodeGenerator::write_env_buffer(std::vector<ProgramParameter> const& parameters, bool pixel_stage, std::string& source,
                                                              ShaderReflection& reflection) {
    source.append("cbuffer EnvBuffer : register(b1)\n");
    source.append("{\n");
    std::int32_t register_offset = 0;
    for (auto const& parameter : parameters) {
        switch (parameter.binding) {
        case ProgramParameterBinding::program_env:
            write_env_parameter(parameter, pixel_stage, register_offset, source, reflection);
            break;
        case ProgramParameterBinding::matrix_model_view_projection:
            write_env_state_parameter(parameter, "uStateMVP", 4, "  float4 uStateMVP[4];\n", register_offset, source, reflection);
            break;
        case ProgramParameterBinding::matrix_model_view:
            write_env_state_parameter(parameter, "uStateMV", 4, "  float4 uStateMV[4];\n", register_offset, source, reflection);
            break;
        case ProgramParameterBinding::matrix_model_view_row:
            write_env_state_parameter(parameter, "uStateMVRow2", 1, "  float4 uStateMVRow2;\n", register_offset, source, reflection);
            break;
        case ProgramParameterBinding::matrix_model_view_inverse:
            write_env_state_parameter(parameter, "uStateMVI", 4, "  float4 uStateMVI[4];\n", register_offset, source, reflection);
            break;
        case ProgramParameterBinding::matrix_inverse_transpose:
            write_env_state_parameter(parameter, "uStateMVIT", 4, "  float4 uStateMVIT[4];\n", register_offset, source, reflection);
            break;
        case ProgramParameterBinding::matrix_model_view_inverse_transpose_row:
            write_env_state_parameter(parameter, "uStateMVITRow3", 1, "  float4 uStateMVITRow3;\n", register_offset, source, reflection);
            break;
        case ProgramParameterBinding::light_diffuse:
            write_env_state_parameter(parameter, "uStateLightDiffuse", 1, "  float4 uStateLightDiffuse;\n", register_offset, source, reflection);
            break;
        case ProgramParameterBinding::light_ambient:
            write_env_state_parameter(parameter, "uStateLightAmbient", 1, "  float4 uStateLightAmbient;\n", register_offset, source, reflection);
            break;
        case ProgramParameterBinding::ambient_mask:
            write_env_state_parameter(parameter, "uStateAmbientMask", 1, "  float4 uStateAmbientMask;\n", register_offset, source, reflection);
            break;
        case ProgramParameterBinding::queue_lod_fade:
            write_env_state_parameter(parameter, "uStateQueueLODFade", 1, "  float4 uStateQueueLODFade;\n", register_offset, source, reflection);
            break;
        default:
            break;
        }
    }
    source.append("}\n\n");
}

void HLSLLowLevelShaderProgramCodeGenerator::write_env_parameter(ProgramParameter const& parameter, bool pixel_stage, std::int32_t& register_offset,
                                                                 std::string& source, ShaderReflection& reflection) {
    auto const reservation = reflection.reserve_env_parameter_range(parameter.index, parameter.count, pixel_stage, register_offset);
    if (reservation == EnvParameterReservation::overlapping) {
        report_error("Overlapping declaration of duplicated env params");
        return;
    }
    auto const name = formatted("eParam%u", static_cast<std::uint32_t>(parameter.index));
    auto const element_count = parameter.array_parameter ? parameter.count : 1;
    add_variable(parameter.name, {.name = name, .component_count = 4, .element_count = element_count});
    if (reservation != EnvParameterReservation::reserved) {
        return;
    }
    source.append("  float4 ");
    source.append(name);
    if (!parameter.array_parameter) {
        source.append(";\n");
        ++register_offset;
        return;
    }
    source.append(formatted("[%u];\n", static_cast<std::uint32_t>(parameter.count)));
    register_offset += parameter.count;
}

void HLSLLowLevelShaderProgramCodeGenerator::write_env_state_parameter(ProgramParameter const& parameter, char const* name, std::int32_t vector_count,
                                                                       char const* declaration, std::int32_t& register_offset, std::string& source,
                                                                       ShaderReflection& reflection) {
    add_variable(parameter.name, {.name = name, .component_count = 4, .element_count = vector_count});
    if (reflection.is_state_parameter_used(parameter.binding)) {
        return;
    }
    source.append(declaration);
    reflection.add_state_parameter_usage(false, parameter.binding, register_offset, vector_count);
    register_offset += vector_count;
}

void HLSLLowLevelShaderProgramCodeGenerator::write_samplers(LowLevelShaderProgram const& program, std::string& source, ShaderReflection& reflection) {
    for (auto const& sampler : program.samplers) {
        auto const sampler_name = formatted("sSampler%u", static_cast<std::uint32_t>(sampler.unit));
        auto const texture_name = formatted("sTexture%u", static_cast<std::uint32_t>(sampler.unit));
        auto const type = static_cast<HLSLVariableType>(sampler.type);
        char const* sampler_declaration = "SamplerState ";
        char const* texture_declaration = nullptr;
        std::int32_t component_count = 4;
        switch (type) {
        case HLSLVariableType::sampler_2d:
            texture_declaration = "Texture2D ";
            break;
        case HLSLVariableType::sampler_cube:
            texture_declaration = "TextureCube ";
            break;
        case HLSLVariableType::sampler_shadow:
            sampler_declaration = "SamplerComparisonState ";
            texture_declaration = "Texture2D ";
            component_count = 1;
            break;
        case HLSLVariableType::sampler_2d_ms:
            texture_declaration = "Texture2DMS<float4> ";
            break;
        default:
            report_error("Internal error: unknown sampler type: %d", static_cast<std::int32_t>(sampler.type));
            continue;
        }
        if (!is_declared(sampler_name)) {
            source.append(sampler_declaration);
            source.append(sampler_name);
            source.append(formatted(" : register(s%u);\n", static_cast<std::uint32_t>(sampler.unit)));
            declared_names.push_back(sampler_name);
            source.append(texture_declaration);
            source.append(texture_name);
            source.append(formatted(" : register(t%u);\n", static_cast<std::uint32_t>(sampler.unit)));
            declared_names.push_back(texture_name);
            if (type == HLSLVariableType::sampler_2d_ms) {
                reflection.multisample_texture = true;
            }
        }
        add_variable(sampler.name, {.name = sampler_name,
                                    .component_count = component_count,
                                    .element_count = 1,
                                    .type = type,
                                    .level_zero = sampler.level_zero});
        texture_names.try_emplace(sampler.name, texture_name);
    }
}

void HLSLLowLevelShaderProgramCodeGenerator::append_float(float value, std::string& code) const {
    ClassicLocaleScope const locale;
    std::string text;
    format_text(text, "%g", static_cast<double>(value));
    code.append(text);
}

void HLSLLowLevelShaderProgramCodeGenerator::write_constants(LowLevelShaderProgram const& program, std::string& source) {
    std::uint32_t index = 0;
    for (auto const& constant : program.constants) {
        auto const name = formatted("cConst%u", index);
        auto const& values = constant.values;
        auto const replicated = values[0] == values[1] && values[0] == values[2] && values[0] == values[3];
        source.append("static const float4 ");
        source.append(name);
        source.append(" = float4(");
        append_float(values[0], source);
        source.append(", ");
        append_float(replicated ? values[0] : values[1], source);
        source.append(", ");
        append_float(replicated ? values[0] : values[2], source);
        source.append(", ");
        append_float(replicated ? values[0] : values[3], source);
        source.append(");\n");
        add_plain_variable(constant.name, name);
        ++index;
    }
}

void HLSLLowLevelShaderProgramCodeGenerator::write_main(LowLevelShaderProgram const& program, std::string& source) {
    if (program.type == ProgramType::vertex) {
        source.append("PixelInputType main(VertexInputType input)\n{\n");
        source.append("  PixelInputType output;\n");
    } else if (program.type == ProgramType::fragment) {
        source.append("PixelOutputType main(PixelInputType input)\n{\n");
        source.append("  PixelOutputType output;\n");
    }
    std::uint32_t index = 0;
    for (auto const& temporary : program.temporaries) {
        source.append("  float4 ");
        auto const name = formatted("tmp%u", index);
        add_plain_variable(temporary, name);
        source.append(name);
        source.append(";\n");
        ++index;
    }
    index = 0;
    for (auto const& address_register : program.address_registers) {
        source.append("  int4 ");
        auto const name = formatted("addr%u", index);
        add_plain_variable(address_register, name);
        source.append(name);
        source.append(";\n");
        ++index;
    }
    for (auto const& instruction : program.instructions) {
        source.append("  ");
        write_instruction(instruction, source);
    }
    source.append("  return output;\n");
    source.append("}\n");
}

void HLSLLowLevelShaderProgramCodeGenerator::write_instruction(Instruction const& instruction, std::string& source) {
    switch (instruction.opcode) {
    case Opcode::comment:
        source.append("// ");
        source.append(instruction.comment);
        source.push_back('\n');
        break;
    case Opcode::move:
        emit_move(instruction, source);
        break;
    case Opcode::add:
        emit_add(instruction, source);
        break;
    case Opcode::subtract:
        emit_subtract(instruction, source);
        break;
    case Opcode::multiply:
        emit_multiply(instruction, source);
        break;
    case Opcode::set_greater_equal:
        emit_set_greater_equal(instruction, source);
        break;
    case Opcode::set_less_than:
        emit_set_less_than(instruction, source);
        break;
    case Opcode::multiply_add:
        emit_multiply_add(instruction, source);
        break;
    case Opcode::reciprocal_square_root:
        emit_reciprocal_square_root(instruction, source);
        break;
    case Opcode::reciprocal:
        emit_reciprocal(instruction, source);
        break;
    case Opcode::exponent_base_two:
        emit_exponent_base_two(instruction, source);
        break;
    case Opcode::logarithm_base_two:
        emit_logarithm_base_two(instruction, source);
        break;
    case Opcode::fraction:
        emit_fraction(instruction, source);
        break;
    case Opcode::lighting:
        emit_lighting(instruction, source);
        break;
    case Opcode::absolute:
        emit_absolute(instruction, source);
        break;
    case Opcode::compare:
        emit_compare(instruction, source);
        break;
    case Opcode::kill:
        emit_kill(instruction, source);
        break;
    case Opcode::discard:
        emit_discard(source);
        break;
    case Opcode::break_loop:
        source.append("break;\n");
        break;
    case Opcode::distance:
        emit_distance(instruction, source);
        break;
    case Opcode::cross_product:
        emit_cross_product(instruction, source);
        break;
    case Opcode::dot_product_2:
        emit_dot_product(instruction, 2, source);
        break;
    case Opcode::dot_product_3:
        emit_dot_product(instruction, 3, source);
        break;
    case Opcode::dot_product_4:
        emit_dot_product(instruction, 4, source);
        break;
    case Opcode::minimum:
        emit_minimum(instruction, source);
        break;
    case Opcode::maximum:
        emit_maximum(instruction, source);
        break;
    case Opcode::power:
        emit_power(instruction, source);
        break;
    case Opcode::texture_projected:
        emit_texture_projected(instruction, source);
        break;
    case Opcode::texture:
        emit_texture(instruction, source);
        break;
    case Opcode::texture_level:
        emit_texture_level(instruction, source);
        break;
    case Opcode::texel_fetch_multisample:
        emit_texel_fetch_multisample(instruction, source);
        break;
    case Opcode::texel_fetch:
        emit_texel_fetch(instruction, source);
        break;
    case Opcode::linear_interpolation:
        emit_linear_interpolation(instruction, source);
        break;
    case Opcode::mix:
        emit_mix(instruction, source);
        break;
    case Opcode::repeat:
        emit_repeat(instruction, source);
        break;
    case Opcode::end_repeat:
        emit_end_repeat(source);
        break;
    case Opcode::if_greater:
        write_condition(instruction, ">", source);
        break;
    case Opcode::if_less:
        write_condition(instruction, "<", source);
        break;
    case Opcode::if_greater_equal:
        write_condition(instruction, ">=", source);
        break;
    case Opcode::if_less_equal:
        write_condition(instruction, "<=", source);
        break;
    case Opcode::if_equal:
        write_condition(instruction, "==", source);
        break;
    case Opcode::if_not_equal:
        write_condition(instruction, "!=", source);
        break;
    case Opcode::else_branch:
        emit_else(source);
        break;
    case Opcode::end_if:
        emit_end_if(source);
        break;
    default:
        report_error("Internal error: unknown function: %d (d3d11)", static_cast<std::int32_t>(instruction.opcode));
        break;
    }
}

void HLSLLowLevelShaderProgramCodeGenerator::append_component(std::int32_t component, std::string& code) {
    switch (component) {
    case 0:
        code.push_back('x');
        break;
    case 1:
        code.push_back('y');
        break;
    case 2:
        code.push_back('z');
        break;
    case 3:
        code.push_back('w');
        break;
    default:
        break;
    }
}

void HLSLLowLevelShaderProgramCodeGenerator::append_vector_constructor(std::int32_t component_count, std::string& code) {
    if (component_count == 2) {
        code.append("float2(");
    } else if (component_count == 3) {
        code.append("float3(");
    } else if (component_count == 4) {
        code.append("float4(");
    }
}

bool HLSLLowLevelShaderProgramCodeGenerator::has_vector_constructor(std::int32_t component_count) {
    return static_cast<std::uint32_t>(component_count - 2) < 3;
}

void HLSLLowLevelShaderProgramCodeGenerator::append_mask_suffix(WriteMask const& mask, std::string& code) {
    if (mask.component_count >= 4) {
        return;
    }
    code.push_back('.');
    for (std::int32_t component = 0; component < 4; ++component) {
        if (mask.components[static_cast<std::size_t>(component)] != 0) {
            append_component(component, code);
        }
    }
}

WriteMask HLSLLowLevelShaderProgramCodeGenerator::destination_write_mask(std::uint8_t mask) {
    if (mask == 0) {
        return {.component_count = 4, .components = {1, 1, 1, 1}};
    }
    WriteMask result{};
    for (std::size_t component = 0; component < result.components.size(); ++component) {
        if ((mask >> component & 1) != 0) {
            result.components[component] = 1;
            ++result.component_count;
        }
    }
    return result;
}

WriteMask HLSLLowLevelShaderProgramCodeGenerator::write_destination_mask(std::uint8_t mask, std::string& code) const {
    auto const result = destination_write_mask(mask);
    if (mask == 0) {
        return result;
    }
    code.push_back('.');
    for (std::int32_t component = 0; component < 4; ++component) {
        if (result.components[static_cast<std::size_t>(component)] != 0) {
            append_component(component, code);
        }
    }
    return result;
}

std::optional<WriteMask> HLSLLowLevelShaderProgramCodeGenerator::write_destination(Instruction const& instruction, std::string& code) {
    auto const* destination = find_variable(instruction.destination);
    if (destination == nullptr) {
        report_error("D3D11CodeGen: Unknown identifier for out register: %s", instruction.destination.c_str());
        return std::nullopt;
    }
    code.append(destination->name);
    return write_destination_mask(instruction.destination_mask, code);
}

void HLSLLowLevelShaderProgramCodeGenerator::write_register_name(Register const& source, std::string& code) {
    auto const* variable = find_variable(source.identifier);
    if (variable == nullptr) {
        report_error("HLSLCodeGen: Unknown identifier for in register: %s", source.identifier.c_str());
        return;
    }
    if (source.sign == -1) {
        code.push_back('-');
    }
    code.append(variable->name);
    if (!source.indexed) {
        if (variable->base_offset == -1) {
            return;
        }
        code.append(formatted("[%u]", static_cast<std::uint32_t>(variable->base_offset)));
        return;
    }
    if (source.index_identifier.empty()) {
        auto offset = source.index_offset;
        if (variable->base_offset != -1) {
            offset += variable->base_offset;
        }
        code.append(formatted("[%u]", static_cast<std::uint32_t>(offset)));
        return;
    }
    code.push_back('[');
    if (auto const* index = find_variable(source.index_identifier); index != nullptr) {
        code.append(index->name);
    }
    if (!source.index_component.empty()) {
        code.push_back('.');
        code.append(source.index_component);
    }
    if (source.index_offset != 0) {
        if (source.index_offset > 0) {
            code.push_back('+');
        }
        code.append(formatted("%u", static_cast<std::uint32_t>(source.index_offset)));
    }
    code.push_back(']');
}

void HLSLLowLevelShaderProgramCodeGenerator::write_source(Register const& source, WriteMask const& mask, std::string& code) {
    write_register_name(source, code);
    auto const& swizzle = source.swizzle;
    auto const replicated = swizzle[0] == swizzle[1] && swizzle[0] == swizzle[2] && swizzle[0] == swizzle[3];
    if (static_cast<std::uint32_t>(mask.component_count - 1) < 3) {
        code.push_back('.');
        for (std::size_t component = 0; component < mask.components.size(); ++component) {
            if (mask.components[component] == 0) {
                continue;
            }
            if (swizzle[0] == 0) {
                append_component(static_cast<std::int32_t>(component), code);
                continue;
            }
            append_component((replicated ? swizzle[0] : swizzle[component]) - 1, code);
        }
        return;
    }
    if (mask.component_count != 4 || swizzle[0] == 0) {
        return;
    }
    if (!replicated) {
        code.push_back('.');
        for (auto const selected : swizzle) {
            append_component(selected - 1, code);
        }
        return;
    }
    switch (swizzle[0]) {
    case 1:
        code.append(".xxxx");
        break;
    case 2:
        code.append(".yyyy");
        break;
    case 3:
        code.append(".zzzz");
        break;
    case 4:
        code.append(".wwww");
        break;
    default:
        break;
    }
}

void HLSLLowLevelShaderProgramCodeGenerator::write_condition(Instruction const& instruction, char const* comparison, std::string& code) {
    constexpr WriteMask FIRST_COMPONENT = {.component_count = 1, .components = {1, 0, 0, 0}};
    code.append("if (");
    write_source(instruction.in_registers[0], FIRST_COMPONENT, code);
    code.append(comparison);
    write_source(instruction.in_registers[1], FIRST_COMPONENT, code);
    code.append("){\n");
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_move(Instruction const& instruction, std::string& code) {
    auto const mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    code.push_back('=');
    if (instruction.saturate) {
        code.append("saturate(");
    }
    write_source(instruction.in_registers[0], *mask, code);
    if (instruction.saturate) {
        code.push_back(')');
    }
    code.append(";\n");
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_add(Instruction const& instruction, std::string& code) {
    auto const mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    code.push_back('=');
    if (instruction.saturate) {
        code.append("saturate(");
    }
    write_source(instruction.in_registers[0], *mask, code);
    auto const& second = instruction.in_registers[1];
    if (second.sign < 0) {
        auto const positive = second.positive_copy();
        code.push_back('-');
        write_source(positive, *mask, code);
    } else {
        code.push_back('+');
        write_source(second, *mask, code);
    }
    if (instruction.saturate) {
        code.push_back(')');
    }
    code.append(";\n");
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_subtract(Instruction const& instruction, std::string& code) {
    auto const mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    code.push_back('=');
    if (instruction.saturate) {
        code.append("saturate(");
    }
    write_source(instruction.in_registers[0], *mask, code);
    auto const& second = instruction.in_registers[1];
    if (second.sign < 0) {
        auto const positive = second.positive_copy();
        code.push_back('+');
        write_source(positive, *mask, code);
    } else {
        code.push_back('-');
        write_source(second, *mask, code);
    }
    if (instruction.saturate) {
        code.push_back(')');
    }
    code.append("; //SUB\n");
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_multiply(Instruction const& instruction, std::string& code) {
    auto const mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    code.push_back('=');
    if (instruction.saturate) {
        code.append("saturate(");
    }
    write_source(instruction.in_registers[0], *mask, code);
    code.append(" * ");
    write_source(instruction.in_registers[1], *mask, code);
    if (instruction.saturate) {
        code.push_back(')');
    }
    code.append(";\n");
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_set_greater_equal(Instruction const& instruction, std::string& code) {
    auto const mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    code.push_back('=');
    write_source(instruction.in_registers[0], *mask, code);
    code.append(" >= ");
    write_source(instruction.in_registers[1], *mask, code);
    code.append("; //SGE\n");
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_set_less_than(Instruction const& instruction, std::string& code) {
    auto const mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    code.push_back('=');
    write_source(instruction.in_registers[0], *mask, code);
    code.append(" < ");
    write_source(instruction.in_registers[1], *mask, code);
    code.append("; //SLT\n");
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_multiply_add(Instruction const& instruction, std::string& code) {
    auto const mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    code.push_back('=');
    if (instruction.saturate) {
        code.append("saturate(");
    }
    write_source(instruction.in_registers[0], *mask, code);
    code.append(" * ");
    write_source(instruction.in_registers[1], *mask, code);
    code.append(" + ");
    write_source(instruction.in_registers[2], *mask, code);
    if (instruction.saturate) {
        code.push_back(')');
    }
    code.append(";\n");
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_vector_function(Instruction const& instruction, char const* function, std::string& code) {
    auto const mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    code.push_back('=');
    append_vector_constructor(mask->component_count, code);
    if (instruction.saturate) {
        code.append("saturate(");
    }
    code.append(function);
    write_source(instruction.in_registers[0], *mask, code);
    code.push_back(')');
    if (instruction.saturate) {
        code.push_back(')');
    }
    if (has_vector_constructor(mask->component_count)) {
        code.push_back(')');
    }
    code.append(";\n");
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_reciprocal_square_root(Instruction const& instruction, std::string& code) {
    emit_vector_function(instruction, "rsqrt(", code);
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_reciprocal(Instruction const& instruction, std::string& code) {
    auto const mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    code.push_back('=');
    append_vector_constructor(mask->component_count, code);
    if (instruction.saturate) {
        code.append("saturate(");
    }
    code.append("1.0 / ");
    write_source(instruction.in_registers[0], *mask, code);
    if (instruction.saturate) {
        code.push_back(')');
    }
    if (has_vector_constructor(mask->component_count)) {
        code.push_back(')');
    }
    code.append(";\n");
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_exponent_base_two(Instruction const& instruction, std::string& code) {
    emit_vector_function(instruction, "exp2(", code);
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_logarithm_base_two(Instruction const& instruction, std::string& code) {
    emit_vector_function(instruction, "log2(", code);
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_fraction(Instruction const& instruction, std::string& code) {
    auto const mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    code.append(" = frac(");
    write_source(instruction.in_registers[0], *mask, code);
    code.append("); //FRC\n");
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_lighting(Instruction const& instruction, std::string& code) {
    code.append("{ // LIT...\n");
    code.append("    float4 tmp = ");
    auto mask = WriteMask{.component_count = 4, .components = {1, 1, 1, 1}};
    write_source(instruction.in_registers[0], mask, code);
    code.append(";\n");
    code.append("    tmp.xy = max(tmp.xy, 0.0);\n");
    code.append("    tmp.w = clamp(tmp.w, -127.9, 127.9);\n");
    code.append("    ");
    if (auto const written = write_destination(instruction, code)) {
        mask = *written;
    }
    code.push_back('=');
    append_vector_constructor(mask.component_count, code);
    auto separated = mask.components[0] != 0;
    if (separated) {
        code.append("1.0");
    }
    if (mask.components[1] != 0) {
        if (separated) {
            code.append(", ");
        }
        code.append("tmp.x");
        separated = true;
    }
    if (mask.components[2] != 0) {
        if (separated) {
            code.append(", ");
        }
        code.append("(tmp.x > 0) ? pow(tmp.y, tmp.w) : 0.0");
        separated = true;
    }
    if (mask.components[3] != 0) {
        if (separated) {
            code.append(", ");
        }
        code.append("1.0");
    }
    if (mask.component_count > 1) {
        code.push_back(')');
    }
    code.append(";\n");
    code.append("  } //...LIT\n");
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_absolute(Instruction const& instruction, std::string& code) {
    auto const mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    code.push_back('=');
    if (instruction.saturate) {
        code.append("saturate(");
    }
    code.append("abs(");
    write_source(instruction.in_registers[0], *mask, code);
    code.push_back(')');
    if (instruction.saturate) {
        code.push_back(')');
    }
    code.append("; //ABS\n");
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_compare(Instruction const& instruction, std::string& code) {
    auto const mask = destination_write_mask(instruction.destination_mask);
    code.append("{ //CMP\n");
    code.append("    ");
    write_destination(instruction, code);
    code.push_back('=');
    if (instruction.saturate) {
        code.append("saturate(");
    }
    code.append("(");
    auto const& condition = instruction.in_registers[0];
    if (condition.sign < 0) {
        auto const positive = condition.positive_copy();
        write_source(positive, mask, code);
        code.append(" > ");
    } else {
        write_source(condition, mask, code);
        code.append(" < ");
    }
    if (mask.component_count == 1) {
        code.append("0.0");
    } else if (mask.component_count == 2) {
        code.append("float2(0.0, 0.0)");
    } else if (mask.component_count == 3) {
        code.append("float3(0.0, 0.0, 0.0)");
    } else if (mask.component_count == 4) {
        code.append("float4(0.0, 0.0, 0.0, 0.0)\n");
    }
    code.append(") ? ");
    write_source(instruction.in_registers[1], mask, code);
    code.append(" : ");
    write_source(instruction.in_registers[2], mask, code);
    if (instruction.saturate) {
        code.push_back(')');
    }
    code.append(";\n");
    code.append("  }\n");
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_kill(Instruction const& instruction, std::string& code) {
    auto const& source = instruction.in_registers[0];
    auto const& swizzle = source.swizzle;
    if (swizzle[0] == 0) {
        code.append("clip(");
        write_register_name(source, code);
        code.append(".xyz);\n");
        return;
    }
    if (swizzle[0] == swizzle[1] && swizzle[0] == swizzle[2] && swizzle[0] == swizzle[3]) {
        code.append("clip(");
        write_register_name(source, code);
        code.push_back('.');
        append_component(swizzle[0] - 1, code);
        code.append(");\n");
        return;
    }
    std::array<bool, 4> used{};
    for (std::size_t component = 0; component < 3; ++component) {
        auto const selected = static_cast<std::uint32_t>(swizzle[component] - 1);
        if (selected < used.size()) {
            used[selected] = true;
        }
    }
    if (!used[0] && !used[1] && !used[2] && !used[3]) {
        return;
    }
    code.append("clip(");
    write_register_name(source, code);
    code.push_back('.');
    for (std::size_t component = 0; component < used.size(); ++component) {
        if (used[component]) {
            append_component(static_cast<std::int32_t>(component), code);
        }
    }
    code.append(");\n");
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_discard(std::string& code) const {
    code.append("discard;\n");
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_distance(Instruction const& instruction, std::string& code) {
    code.append("{ // DST...\n");
    code.append("    float2 tmp0 = ");
    write_source(instruction.in_registers[0], {.component_count = 2, .components = {0, 1, 1, 0}}, code);
    code.append(";\n");
    code.append("    float2 tmp1 = ");
    auto mask = WriteMask{.component_count = 2, .components = {0, 0, 1, 1}};
    write_source(instruction.in_registers[1], mask, code);
    code.append(";\n");
    code.append("    ");
    if (auto const written = write_destination(instruction, code)) {
        mask = *written;
    }
    code.push_back('=');
    append_vector_constructor(mask.component_count, code);
    auto separated = mask.components[0] != 0;
    if (separated) {
        code.append("1.0");
    }
    if (mask.components[1] != 0) {
        if (separated) {
            code.append(", ");
        }
        code.append("tmp0[0] * tmp1[0]");
        separated = true;
    }
    if (mask.components[2] != 0) {
        if (separated) {
            code.append(", ");
        }
        code.append("tmp0[1]");
        separated = true;
    }
    if (mask.components[3] != 0) {
        if (separated) {
            code.append(", ");
        }
        code.append("tmp1[1]");
    }
    if (mask.component_count > 1) {
        code.push_back(')');
    }
    code.append(";\n");
    code.append("  } //...DST\n");
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_cross_product(Instruction const& instruction, std::string& code) {
    constexpr WriteMask SOURCE_MASK = {.component_count = 3, .components = {1, 1, 1, 0}};
    auto const mask = destination_write_mask(instruction.destination_mask);
    if (mask.component_count == 4) {
        write_destination(instruction, code);
        code.append(" = float4(");
        if (instruction.saturate) {
            code.append("saturate(");
        }
        code.append("cross(");
        write_source(instruction.in_registers[0], SOURCE_MASK, code);
        code.push_back(',');
        write_source(instruction.in_registers[1], SOURCE_MASK, code);
        code.push_back(')');
        if (instruction.saturate) {
            code.push_back(')');
        }
        code.append(", 0.0); //XPD\n");
        return;
    }
    if (mask.component_count == 3 && mask.components[3] == 0) {
        write_destination(instruction, code);
        code.push_back('=');
        if (instruction.saturate) {
            code.append("saturate(");
        }
        code.append("cross(");
        write_source(instruction.in_registers[0], SOURCE_MASK, code);
        code.append(", ");
        write_source(instruction.in_registers[1], SOURCE_MASK, code);
        code.push_back(')');
        if (instruction.saturate) {
            code.push_back(')');
        }
        code.append("; //XPD\n");
        return;
    }
    code.append("{ // XPD...\n");
    code.append("    float3 tmp = ");
    if (instruction.saturate) {
        code.append("saturate(");
    }
    code.append("cross(");
    write_source(instruction.in_registers[0], SOURCE_MASK, code);
    code.append(", ");
    write_source(instruction.in_registers[1], SOURCE_MASK, code);
    code.push_back(')');
    if (instruction.saturate) {
        code.push_back(')');
    }
    code.append(";\n");
    code.append("    ");
    write_destination(instruction, code);
    code.push_back('=');
    if (mask.component_count == 2) {
        code.append("float2(");
    } else if (mask.component_count == 3) {
        code.append("float3(");
    }
    auto separated = mask.components[0] != 0;
    if (separated) {
        code.append("tmp.x");
    }
    if (mask.components[1] != 0) {
        if (separated) {
            code.append(", ");
        }
        code.append("tmp.y");
        separated = true;
    }
    if (mask.components[2] != 0) {
        if (separated) {
            code.append(", ");
        }
        code.append("tmp.z");
        separated = true;
    }
    if (mask.components[3] != 0) {
        if (separated) {
            code.append(", ");
        }
        code.append("0.0");
    }
    if (mask.component_count > 1) {
        code.push_back(')');
    }
    code.append(";\n");
    code.append("  }  // ...XPD\n");
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_dot_product(Instruction const& instruction, std::int32_t dimension, std::string& code) {
    auto mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    code.push_back('=');
    if (instruction.saturate) {
        code.append("saturate(");
    }
    code.append("dot(");
    if (dimension == 2) {
        mask = WriteMask{.component_count = 2, .components = {1, 1, 0, 0}};
    } else if (dimension == 3) {
        mask = WriteMask{.component_count = 3, .components = {1, 1, 1, 0}};
    } else if (dimension == 4) {
        mask = WriteMask{.component_count = 4, .components = {1, 1, 1, 1}};
    } else {
        report_error("D3D11CodeGen: internal error: unknown dp dim: %d", dimension);
    }
    write_source(instruction.in_registers[0], *mask, code);
    code.append(", ");
    write_source(instruction.in_registers[1], *mask, code);
    code.push_back(')');
    if (instruction.saturate) {
        code.push_back(')');
    }
    code.append(";\n");
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_binary_function(Instruction const& instruction, char const* function, char const* suffix,
                                                                  std::string& code) {
    auto const mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    code.push_back('=');
    if (instruction.saturate) {
        code.append("saturate(");
    }
    code.append(function);
    write_source(instruction.in_registers[0], *mask, code);
    code.append(", ");
    write_source(instruction.in_registers[1], *mask, code);
    code.push_back(')');
    if (instruction.saturate) {
        code.push_back(')');
    }
    code.append(suffix);
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_minimum(Instruction const& instruction, std::string& code) {
    emit_binary_function(instruction, "min(", "; //MIN\n", code);
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_maximum(Instruction const& instruction, std::string& code) {
    emit_binary_function(instruction, "max(", "; //MAX\n", code);
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_power(Instruction const& instruction, std::string& code) {
    emit_binary_function(instruction, "pow(", "; //POW\n", code);
}

bool HLSLLowLevelShaderProgramCodeGenerator::find_sampler(Register const& sampler_register, HLSLVariable const*& sampler,
                                                          std::string const*& texture_name) {
    sampler = find_variable(sampler_register.identifier);
    texture_name = find_texture_name(sampler_register.identifier);
    if (sampler != nullptr && texture_name != nullptr) {
        return true;
    }
    report_error("D3D11CodeGen: Unknown identifier for in register: %s", sampler_register.identifier.c_str());
    return false;
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_texture_projected(Instruction const& instruction, std::string& code) {
    auto const& sampler_register = instruction.in_registers[0];
    auto const* sampler = find_variable(sampler_register.identifier);
    auto const* texture_name = find_texture_name(sampler_register.identifier);
    if (sampler == nullptr) {
        report_error("D3D11CodeGen: Unknown identifier for in register: %s", sampler_register.identifier.c_str());
        return;
    }
    if (texture_name == nullptr) {
        report_error("Unknown sampler: %s", sampler_register.identifier.c_str());
        return;
    }
    auto const type = sampler->type;
    code.append("{\n");
    auto coordinate_mask = WriteMask{.component_count = 2, .components = {1, 1, 0, 0}};
    if (type == HLSLVariableType::sampler_shadow || type == HLSLVariableType::sampler_cube) {
        code.append("    float3 tmp = ");
        coordinate_mask = {.component_count = 3, .components = {1, 1, 1, 0}};
    } else {
        code.append("    float2 tmp = ");
    }
    auto const& coordinate = instruction.in_registers[1];
    write_source(coordinate, coordinate_mask, code);
    code.append(" / ");
    auto mask = WriteMask{.component_count = 1, .components = {0, 0, 0, 1}};
    write_source(coordinate, mask, code);
    code.append(";\n");
    code.append("    ");
    if (auto const written = write_destination(instruction, code)) {
        mask = *written;
    }
    if (mask.component_count > 0) {
        code.push_back('=');
        code.append(*texture_name);
        if (type == HLSLVariableType::sampler_shadow) {
            code.append(".SampleCmpLevelZero(");
            code.append(sampler->name);
            code.append(", tmp.xy, tmp.z)");
        } else if (!sampler->level_zero) {
            code.append(".Sample(");
            code.append(sampler->name);
            code.append(", tmp)");
        } else {
            code.append(".SampleLevel(");
            code.append(sampler->name);
            code.append(", tmp, 0)");
        }
        if (type != HLSLVariableType::sampler_shadow) {
            append_mask_suffix(mask, code);
        }
        code.append(";\n");
    }
    code.append("  }\n");
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_texture(Instruction const& instruction, std::string& code) {
    auto const mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    HLSLVariable const* sampler = nullptr;
    std::string const* texture_name = nullptr;
    if (!find_sampler(instruction.in_registers[0], sampler, texture_name)) {
        return;
    }
    auto const type = sampler->type;
    auto const& coordinate = instruction.in_registers[1];
    code.push_back('=');
    if (type == HLSLVariableType::sampler_shadow) {
        append_vector_constructor(mask->component_count, code);
    }
    code.append(*texture_name);
    if (type == HLSLVariableType::sampler_shadow) {
        code.append(".SampleCmpLevelZero(");
        code.append(sampler->name);
        code.push_back(',');
        write_source(coordinate, {.component_count = 2, .components = {1, 1, 0, 0}}, code);
        code.push_back(',');
        write_source(coordinate, {.component_count = 1, .components = {0, 0, 1, 0}}, code);
        code.push_back(')');
        if (has_vector_constructor(mask->component_count)) {
            code.push_back(')');
        }
        code.append(";\n");
        return;
    }
    code.append(sampler->level_zero ? ".SampleLevel(" : ".Sample(");
    code.append(sampler->name);
    code.push_back(',');
    if (type == HLSLVariableType::sampler_cube) {
        write_source(coordinate, {.component_count = 3, .components = {1, 1, 1, 0}}, code);
    } else {
        write_source(coordinate, {.component_count = 2, .components = {1, 1, 0, 0}}, code);
    }
    code.append(sampler->level_zero ? ", 0)" : ")");
    append_mask_suffix(*mask, code);
    code.append(";\n");
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_texture_level(Instruction const& instruction, std::string& code) {
    auto const mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    HLSLVariable const* sampler = nullptr;
    std::string const* texture_name = nullptr;
    if (!find_sampler(instruction.in_registers[0], sampler, texture_name)) {
        return;
    }
    auto const& coordinate = instruction.in_registers[1];
    code.push_back('=');
    code.append(*texture_name);
    code.append(".SampleLevel(");
    code.append(sampler->name);
    code.push_back(',');
    if (sampler->type == HLSLVariableType::sampler_cube) {
        write_source(coordinate, {.component_count = 3, .components = {1, 1, 1, 0}}, code);
    } else {
        write_source(coordinate, {.component_count = 2, .components = {1, 1, 0, 0}}, code);
    }
    code.push_back(',');
    write_source(coordinate, {.component_count = 1, .components = {0, 0, 0, 1}}, code);
    code.push_back(')');
    append_mask_suffix(*mask, code);
    code.append(";\n");
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_texel_fetch_multisample(Instruction const& instruction, std::string& code) {
    auto const mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    HLSLVariable const* sampler = nullptr;
    std::string const* texture_name = nullptr;
    if (!find_sampler(instruction.in_registers[0], sampler, texture_name)) {
        return;
    }
    code.push_back('=');
    code.append(*texture_name);
    code.append(".Load(int2(");
    write_source(instruction.in_registers[1], {.component_count = 2, .components = {1, 1, 0, 0}}, code);
    code.append("), ");
    auto const& sample = instruction.in_registers[2];
    ASSERT(sample.type == RegisterType::ms_fetch);
    if (sample.index < 0) {
        code.append("input.vfSampleIndex");
    } else {
        code.append(formatted("%d", sample.index));
    }
    code.push_back(')');
    append_mask_suffix(*mask, code);
    code.append(";\n");
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_texel_fetch(Instruction const& instruction, std::string& code) {
    auto const mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    HLSLVariable const* sampler = nullptr;
    std::string const* texture_name = nullptr;
    if (!find_sampler(instruction.in_registers[0], sampler, texture_name)) {
        return;
    }
    code.push_back('=');
    code.append(*texture_name);
    code.append(".Load(int3(int2(");
    write_source(instruction.in_registers[1], {.component_count = 2, .components = {1, 1, 0, 0}}, code);
    code.append("), 0))");
    append_mask_suffix(*mask, code);
    code.append(";\n");
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_lerp(Instruction const& instruction, std::size_t first, std::size_t third, std::string& code) {
    auto const mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    code.push_back('=');
    if (instruction.saturate) {
        code.append("saturate(");
    }
    code.append("lerp(");
    write_source(instruction.in_registers[first], *mask, code);
    code.append(", ");
    write_source(instruction.in_registers[1], *mask, code);
    code.append(", ");
    write_source(instruction.in_registers[third], *mask, code);
    code.push_back(')');
    if (instruction.saturate) {
        code.push_back(')');
    }
    code.append(";\n");
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_linear_interpolation(Instruction const& instruction, std::string& code) {
    emit_lerp(instruction, 2, 0, code);
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_mix(Instruction const& instruction, std::string& code) {
    emit_lerp(instruction, 0, 2, code);
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_repeat(Instruction const& instruction, std::string& code) {
    auto const& count = instruction.in_registers[0];
    if (count.type == RegisterType::repeat_count) {
        code.append(formatted("for (int _i=0; _i < %d; ++_i) {\n", count.index));
        return;
    }
    if (count.type != RegisterType::loop_register) {
        code.append("if (false) {\n");
        return;
    }
    if (static_cast<std::uint32_t>(count.index) >= 4) {
        report_error("D3D11CodeGen: Unknown loop register index: %d", count.index);
        return;
    }
    code.append(formatted("for (int _i=0; _i < uStateLoopParam%c; ++_i) {\n", '0' + count.index));
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_end_repeat(std::string& code) const {
    code.append("}\n");
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_else(std::string& code) const {
    code.append("} else {\n");
}

void HLSLLowLevelShaderProgramCodeGenerator::emit_end_if(std::string& code) const {
    code.append("}\n");
}
}
