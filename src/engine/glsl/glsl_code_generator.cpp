#include "engine/glsl/glsl_code_generator.hpp"

#include "engine/allege.hpp"
#include "engine/lowlevelshader/low_level_shader_program_code_generator.hpp"
#include "engine/lowlevelshader/write_mask.hpp"
#include "engine/glsl/glsl_low_level_shader_program_code_generator.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>

namespace engine::glsl {
using lowlevelshader::Instruction;
using lowlevelshader::Register;
using lowlevelshader::RegisterType;
using lowlevelshader::WriteMask;

namespace {
constexpr std::array LETTERS = {'x', 'y', 'z', 'w'};
constexpr std::array<char const*, 3> VECTOR_CONSTRUCTORS = {"vec2(", "vec3(", "vec4("};
constexpr std::array<char const*, 4> REPLICATED_SWIZZLES = {".xxxx", ".yyyy", ".zzzz", ".wwww"};
constexpr WriteMask FULL_MASK = {.component_count = 4, .components = {1, 1, 1, 1}};

}

void GLSLLowLevelShaderProgramCodeGenerator::append_component(std::string& code, std::uint8_t selected) {
    if (is_component(selected)) {
        code.push_back(LETTERS[static_cast<std::uint8_t>(selected - 1)]);
    }
}

template <typename Value>
void GLSLLowLevelShaderProgramCodeGenerator::append_formatted(std::string& code, char const* format, Value value) {
    std::array<char, 0x100> buffer{};
    std::snprintf(buffer.data(), buffer.size(), format, value);
    code.append(buffer.data());
}

WriteMask GLSLLowLevelShaderProgramCodeGenerator::write_destination_mask(std::uint8_t mask, std::int32_t component_count,
                                                                        std::string& code) const {
    if (component_count == 1) {
        return {.component_count = 1, .components = {1, 0, 0, 0}};
    }
    ASSERT(component_count == 4);
    if (mask == 0) {
        return FULL_MASK;
    }
    code.push_back('.');
    WriteMask result{};
    for (std::size_t component = 0; component < LETTERS.size(); ++component) {
        if ((mask >> component & 1) == 0) {
            continue;
        }
        code.push_back(LETTERS[component]);
        result.components[component] = 1;
        ++result.component_count;
    }
    return result;
}

void GLSLLowLevelShaderProgramCodeGenerator::write_register_name(Register const& source, std::string& code) {
    auto const* variable = find_variable(source.identifier);
    if (variable == nullptr) {
        report_error("Unknown identifier: %s", source.identifier.c_str());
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
        append_formatted(code, "[%u]", static_cast<std::uint32_t>(variable->base_offset));
        return;
    }
    auto base_offset = variable->base_offset == -1 ? 0 : variable->base_offset;
    if (source.index_identifier.empty()) {
        append_formatted(code, "[%u]", static_cast<std::uint32_t>(base_offset + source.index_offset));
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
    auto offset = base_offset + source.index_offset;
    if (offset != 0) {
        if (offset >= 1) {
            code.push_back('+');
        }
        append_formatted(code, "%d", offset);
    }
    code.push_back(']');
}

void GLSLLowLevelShaderProgramCodeGenerator::write_source(Register const& source, WriteMask const& mask, std::string& code) {
    write_register_name(source, code);
    auto const& swizzle = source.swizzle;
    if (static_cast<std::uint32_t>(mask.component_count - 1) <= 2) {
        code.push_back('.');
        for (std::size_t component = 0; component < LETTERS.size(); ++component) {
            if (mask.components[component] == 0) {
                continue;
            }
            if (swizzle[0] == 0) {
                code.push_back(LETTERS[component]);
                continue;
            }
            append_component(code, swizzle[component]);
        }
        return;
    }
    if (mask.component_count != 4 || swizzle[0] == 0) {
        return;
    }
    if (swizzle[0] == swizzle[1] && swizzle[0] == swizzle[2] && swizzle[0] == swizzle[3]) {
        if (!is_component(swizzle[0])) {
            return;
        }
        code.append(REPLICATED_SWIZZLES[static_cast<std::uint8_t>(swizzle[0] - 1)]);
        return;
    }
    code.push_back('.');
    for (auto selected : swizzle) {
        append_component(code, selected);
    }
}

void GLSLLowLevelShaderProgramCodeGenerator::emit_reciprocal_square_root(Instruction const& instruction, std::string& code) {
    auto mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    code.push_back('=');
    auto constructor = static_cast<std::uint32_t>(mask->component_count - 2);
    if (constructor <= 2) {
        code.append(VECTOR_CONSTRUCTORS[constructor]);
    }
    if (instruction.saturate) {
        code.append("clamp(");
    }
    code.append("inversesqrt(");
    write_source(instruction.in_registers[0], *mask, code);
    code.push_back(')');
    if (instruction.saturate) {
        code.append(",0.0,1.0)");
    }
    if (constructor <= 2) {
        code.push_back(')');
    }
    code.append(";\n");
}

void GLSLLowLevelShaderProgramCodeGenerator::emit_reciprocal(Instruction const& instruction, std::string& code) {
    auto mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    code.push_back('=');
    auto constructor = static_cast<std::uint32_t>(mask->component_count - 2);
    if (constructor <= 2) {
        code.append(VECTOR_CONSTRUCTORS[constructor]);
    }
    if (instruction.saturate) {
        code.append("clamp(");
    }
    code.append("1.0/");
    write_source(instruction.in_registers[0], *mask, code);
    if (instruction.saturate) {
        code.append(",0.0,1.0)");
    }
    if (constructor <= 2) {
        code.push_back(')');
    }
    code.append(";\n");
}

void GLSLLowLevelShaderProgramCodeGenerator::emit_exponent_base_two(Instruction const& instruction, std::string& code) {
    auto mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    code.push_back('=');
    auto constructor = static_cast<std::uint32_t>(mask->component_count - 2);
    if (constructor <= 2) {
        code.append(VECTOR_CONSTRUCTORS[constructor]);
    }
    if (instruction.saturate) {
        code.append("clamp(");
    }
    code.append("exp2(");
    write_source(instruction.in_registers[0], *mask, code);
    code.push_back(')');
    if (instruction.saturate) {
        code.append(",0.0,1.0)");
    }
    if (constructor <= 2) {
        code.push_back(')');
    }
    code.append(";\n");
}

void GLSLLowLevelShaderProgramCodeGenerator::emit_logarithm_base_two(Instruction const& instruction, std::string& code) {
    auto mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    code.push_back('=');
    auto constructor = static_cast<std::uint32_t>(mask->component_count - 2);
    if (constructor <= 2) {
        code.append(VECTOR_CONSTRUCTORS[constructor]);
    }
    if (instruction.saturate) {
        code.append("clamp(");
    }
    code.append("log2(");
    write_source(instruction.in_registers[0], *mask, code);
    code.push_back(')');
    if (instruction.saturate) {
        code.append(",0.0,1.0)");
    }
    if (constructor <= 2) {
        code.push_back(')');
    }
    code.append(";\n");
}

void GLSLLowLevelShaderProgramCodeGenerator::emit_lighting(Instruction const& instruction, std::string& code) {
    code.append("{ // LIT...\n    vec4 tmp = ");
    write_source(instruction.in_registers[0], FULL_MASK, code);
    code.append(";\n    tmp.xy = max(tmp.xy, 0.0);\n    tmp.w = clamp(tmp.w, -127.9, 127.9);\n    ");
    auto mask = write_destination(instruction, code);
    auto const components = mask ? mask->components : std::array<std::uint8_t, 4>{};
    auto component_count = mask ? mask->component_count : 2;
    code.push_back('=');
    append_vector_constructor(code, component_count);
    append_component_list(code, components, {"1.0", "tmp.x", "(tmp.x > 0) ? pow(tmp.y, tmp.w) : 0.0", "1.0"});
    if (component_count >= 2) {
        code.push_back(')');
    }
    code.append(";\n  } //...LIT\n");
}

void GLSLLowLevelShaderProgramCodeGenerator::emit_dot_product(Instruction const& instruction, std::int32_t dimension, std::string& code) {
    auto mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    code.push_back('=');
    auto constructor = static_cast<std::uint32_t>(mask->component_count - 2);
    if (constructor <= 2) {
        code.append(VECTOR_CONSTRUCTORS[constructor]);
    }
    if (instruction.saturate) {
        code.append("clamp(");
    }
    code.append("dot(");
    WriteMask source_mask{};
    if (dimension == 4) {
        source_mask = FULL_MASK;
    } else if (dimension == 3) {
        source_mask = {.component_count = 3, .components = {1, 1, 1, 0}};
    } else if (dimension == 2) {
        source_mask = {.component_count = 2, .components = {1, 1, 0, 0}};
    } else {
        report_error("GLSLCodeGen: internal error: unknown dp dim: %d", dimension);
    }
    write_source(instruction.in_registers[0], source_mask, code);
    code.push_back(',');
    write_source(instruction.in_registers[1], source_mask, code);
    code.push_back(')');
    if (instruction.saturate) {
        code.append(",0.0,1.0)");
    }
    if (constructor <= 2) {
        code.push_back(')');
    }
    code.append(";\n");
}

void GLSLLowLevelShaderProgramCodeGenerator::emit_texture_projected(Instruction const& instruction, std::string& code) {
    auto mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    auto const& sampler_register = instruction.in_registers[0];
    auto const* sampler = find_variable(sampler_register.identifier);
    if (sampler == nullptr) {
        report_error("Unknown identifier: %s", sampler_register.identifier.c_str());
        return;
    }
    auto const level_zero = sampler->level_zero;
    auto type = sampler->type;
    code.push_back('=');
    auto constructor = static_cast<std::uint32_t>(mask->component_count - 2);
    if (type == VariableType::sampler_shadow && constructor <= 2) {
        code.append(VECTOR_CONSTRUCTORS[constructor]);
    }
    code.append(level_zero ? "textureProjLod(" : "textureProj(");
    code.append(sampler->name);
    code.push_back(',');
    write_source(instruction.in_registers[1], FULL_MASK, code);
    if (level_zero) {
        code.append(",0)");
    } else {
        code.push_back(')');
    }
    if (type == VariableType::sampler_shadow) {
        if (constructor < 3) {
            code.push_back(')');
        }
        code.append(";\n");
        return;
    }
    mask->append_selected_components(code);
    code.append(";\n");
}

void GLSLLowLevelShaderProgramCodeGenerator::emit_texture(Instruction const& instruction, std::string& code) {
    auto mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    auto const& sampler_register = instruction.in_registers[0];
    auto const* sampler = find_variable(sampler_register.identifier);
    if (sampler == nullptr) {
        report_error("Unknown identifier: %s", sampler_register.identifier.c_str());
        return;
    }
    auto const level_zero = sampler->level_zero;
    auto type = sampler->type;
    code.push_back('=');
    auto constructor = static_cast<std::uint32_t>(mask->component_count - 2);
    if (type == VariableType::sampler_shadow && constructor <= 2) {
        code.append(VECTOR_CONSTRUCTORS[constructor]);
    }
    code.append(level_zero ? "textureLod(" : "texture(");
    code.append(sampler->name);
    code.push_back(',');
    std::uint8_t three_dimensional = type == VariableType::sampler_cube || type == VariableType::sampler_shadow ? 1 : 0;
    WriteMask coordinate_mask = {.component_count = 2 + three_dimensional, .components = {1, 1, three_dimensional, 0}};
    write_source(instruction.in_registers[1], coordinate_mask, code);
    if (level_zero) {
        code.append(",0)");
    } else {
        code.push_back(')');
    }
    if (type == VariableType::sampler_shadow) {
        if (constructor < 3) {
            code.push_back(')');
        }
        code.append(";\n");
        return;
    }
    mask->append_selected_components(code);
    code.append(";\n");
}

void GLSLLowLevelShaderProgramCodeGenerator::emit_texel_fetch_multisample(Instruction const& instruction, std::string& code) {
    auto mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    auto const& sampler_register = instruction.in_registers[0];
    auto const* sampler = find_variable(sampler_register.identifier);
    if (sampler == nullptr) {
        report_error("Unknown identifier: %s", sampler_register.identifier.c_str());
        return;
    }
    code.append("=texelFetch(");
    code.append(sampler->name);
    code.append(",ivec2(");
    write_source(instruction.in_registers[1], {.component_count = 2, .components = {1, 1, 0, 0}}, code);
    code.append("),");
    auto const& sample = instruction.in_registers[2];
    ASSERT(sample.type == RegisterType::ms_fetch);
    if (sample.index == -1) {
        code.append("gl_SampleID");
    } else {
        append_formatted(code, "%d", sample.index);
    }
    code.push_back(')');
    mask->append_selected_components(code);
    code.append(";\n");
}

void GLSLLowLevelShaderProgramCodeGenerator::emit_repeat(Instruction const& instruction, std::string& code) {
    auto const& count = instruction.in_registers[0];
    if (count.type == RegisterType::loop_register) {
        if (static_cast<std::uint32_t>(count.index) >= 4) {
            report_error("GLSLCodeGen: Unknown loop register index: %d", count.index);
            return;
        }
        append_formatted(code, "for (int _i=0; _i < uStateLoopParam%c; ++_i) {\n", count.index + '0');
        return;
    }
    if (count.type == RegisterType::repeat_count) {
        append_formatted(code, "for (int _i=0; _i < %d; ++_i) {\n", count.index);
        return;
    }
    code.append("if (false) {\n");
}
}
