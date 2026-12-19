#include "engine/glsl/glsl_low_level_shader_program_code_generator.hpp"

#include "engine/allege.hpp"
#include "engine/lowlevelshader/low_level_shader_program_code_generator.hpp"
#include "engine/lowlevelshader/write_mask.hpp"
#include "engine/glsl/glsl_code_generator.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace engine::glsl {
using lowlevelshader::DestinationType;
using lowlevelshader::Instruction;
using lowlevelshader::ProgramParameterBinding;
using lowlevelshader::Register;
using lowlevelshader::RegisterType;
using lowlevelshader::WriteMask;

namespace {
constexpr std::array<char const*, 3> ZERO_VECTOR_SUFFIXES = {", vec2(0.0))", ", vec3(0.0))", ", vec4(0.0))"};

constexpr std::array<char const*, 4> ADDRESS_CONVERSIONS = {"int(floor(", "ivec2(floor(", "ivec3(floor(", "ivec4(floor("};
}

bool GLSLLowLevelShaderProgramCodeGenerator::is_component(std::uint8_t selected) {
    return static_cast<std::uint8_t>(selected - 1) < 4;
}

void GLSLLowLevelShaderProgramCodeGenerator::append_component_list(std::string& code, std::array<std::uint8_t, 4> const& components,
                                                                   std::array<char const*, 4> const& expressions) {
    auto written = false;
    for (std::size_t component = 0; component < expressions.size(); ++component) {
        if ((components[component] & 1) == 0) {
            continue;
        }
        if (written) {
            code.push_back(',');
        }
        code.append(expressions[component]);
        written = true;
    }
}

void GLSLLowLevelShaderProgramCodeGenerator::append_vector_constructor(std::string& code, std::int32_t component_count) {
    if (component_count == 2) {
        code.append("vec2(");
        return;
    }
    if (component_count == 4) {
        code.append("vec4(");
        return;
    }
    if (component_count == 3) {
        code.append("vec3(");
    }
}

GLSLVariable const* GLSLLowLevelShaderProgramCodeGenerator::find_variable(std::string const& identifier) const {
    auto found = variables.find(identifier);
    if (found == variables.end()) {
        return nullptr;
    }
    return &found->second;
}

std::optional<WriteMask> GLSLLowLevelShaderProgramCodeGenerator::write_destination(Instruction const& instruction, std::string& code) {
    auto const* destination = find_variable(instruction.destination);
    if (destination == nullptr) {
        report_error("Unknown identifier: %s", instruction.destination.c_str());
        return std::nullopt;
    }
    code.append(destination->name);
    return write_destination_mask(instruction.destination_mask, destination->component_count, code);
}

void GLSLLowLevelShaderProgramCodeGenerator::emit_move(Instruction const& instruction, std::string& code) {
    auto mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    code.push_back('=');
    if (instruction.destination_type == DestinationType::address) {
        if (static_cast<std::uint32_t>(mask->component_count) <= 4) {
            code.append(ADDRESS_CONVERSIONS[static_cast<std::size_t>(mask->component_count - 1)]);
        }
        write_source(instruction.in_registers[0], *mask, code);
        code.append("));\n");
        return;
    }
    if (instruction.saturate) {
        code.append("clamp(");
    }
    write_source(instruction.in_registers[0], *mask, code);
    if (instruction.saturate) {
        code.append(", 0.0, 1.0)");
    }
    code.append(";\n");
}

void GLSLLowLevelShaderProgramCodeGenerator::emit_add(Instruction const& instruction, std::string& code) {
    auto mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    code.push_back('=');
    if (instruction.saturate) {
        code.append("clamp(");
    }
    write_source(instruction.in_registers[0], *mask, code);
    auto const& second = instruction.in_registers[1];
    if (second.sign >= 0) {
        code.push_back('+');
        write_source(second, *mask, code);
    } else {
        auto positive = second.positive_copy();
        code.push_back('-');
        write_source(positive, *mask, code);
    }
    if (instruction.saturate) {
        code.append(",0.0,1.0)");
    }
    code.append(";\n");
}

void GLSLLowLevelShaderProgramCodeGenerator::emit_subtract(Instruction const& instruction, std::string& code) {
    auto mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    code.push_back('=');
    if (instruction.saturate) {
        code.append("clamp(");
    }
    write_source(instruction.in_registers[0], *mask, code);
    auto const& second = instruction.in_registers[1];
    if (second.sign >= 0) {
        code.push_back('-');
        write_source(second, *mask, code);
    } else {
        auto positive = second.positive_copy();
        code.push_back('+');
        write_source(positive, *mask, code);
    }
    if (instruction.saturate) {
        code.append(",0.0,1.0)");
    }
    code.append(";\n");
}

void GLSLLowLevelShaderProgramCodeGenerator::emit_multiply(Instruction const& instruction, std::string& code) {
    auto mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    code.push_back('=');
    if (instruction.saturate) {
        code.append("clamp(");
    }
    write_source(instruction.in_registers[0], *mask, code);
    code.push_back('*');
    write_source(instruction.in_registers[1], *mask, code);
    if (instruction.saturate) {
        code.append(",0.0,1.0)");
    }
    code.append(";\n");
}

void GLSLLowLevelShaderProgramCodeGenerator::emit_set_greater_equal(Instruction const& instruction, std::string& code) {
    auto mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    code.push_back('=');
    auto constructor = static_cast<std::uint32_t>(mask->component_count - 1);
    if (constructor == 0) {
        code.append("float(");
        write_source(instruction.in_registers[0], *mask, code);
        code.append(">=");
        write_source(instruction.in_registers[1], *mask, code);
        code.append(");\n");
        return;
    }
    if (constructor == 1) {
        code.append("vec2(greaterThanEqual(");
    } else if (constructor == 2) {
        code.append("vec3(greaterThanEqual(");
    } else if (constructor == 3) {
        code.append("vec4(greaterThanEqual(");
    }
    write_source(instruction.in_registers[0], *mask, code);
    code.push_back(',');
    write_source(instruction.in_registers[1], *mask, code);
    code.push_back(')');
    code.append(");\n");
}

void GLSLLowLevelShaderProgramCodeGenerator::emit_set_less_than(Instruction const& instruction, std::string& code) {
    auto mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    code.push_back('=');
    auto constructor = static_cast<std::uint32_t>(mask->component_count - 1);
    if (constructor == 0) {
        code.append("float(");
        write_source(instruction.in_registers[0], *mask, code);
        code.push_back('<');
        write_source(instruction.in_registers[1], *mask, code);
        code.append(");\n");
        return;
    }
    if (constructor == 1) {
        code.append("vec2(lessThan(");
    } else if (constructor == 2) {
        code.append("vec3(lessThan(");
    } else if (constructor == 3) {
        code.append("vec4(lessThan(");
    }
    write_source(instruction.in_registers[0], *mask, code);
    code.push_back(',');
    write_source(instruction.in_registers[1], *mask, code);
    code.push_back(')');
    code.append(");\n");
}

void GLSLLowLevelShaderProgramCodeGenerator::emit_multiply_add(bool fused, Instruction const& instruction, std::string& code) {
    auto mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    code.push_back('=');
    if (instruction.saturate) {
        code.append("clamp(");
    }
    if (fused) {
        code.append("fma(");
        write_source(instruction.in_registers[0], *mask, code);
        code.push_back(',');
        write_source(instruction.in_registers[1], *mask, code);
        code.push_back(',');
        write_source(instruction.in_registers[2], *mask, code);
        code.push_back(')');
    } else {
        write_source(instruction.in_registers[0], *mask, code);
        code.push_back('*');
        write_source(instruction.in_registers[1], *mask, code);
        code.push_back('+');
        write_source(instruction.in_registers[2], *mask, code);
    }
    if (instruction.saturate) {
        code.append(",0.0,1.0)");
    }
    code.append(";\n");
}

void GLSLLowLevelShaderProgramCodeGenerator::emit_fraction(Instruction const& instruction, std::string& code) {
    auto mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    code.append("=fract(");
    write_source(instruction.in_registers[0], *mask, code);
    code.append(");\n");
}

void GLSLLowLevelShaderProgramCodeGenerator::emit_absolute(Instruction const& instruction, std::string& code) {
    auto mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    code.push_back('=');
    if (instruction.saturate) {
        code.append("clamp(");
    }
    code.append("abs(");
    write_source(instruction.in_registers[0], *mask, code);
    code.push_back(')');
    if (instruction.saturate) {
        code.append(",0.0,1.0)");
    }
    code.append(";\n");
}

void GLSLLowLevelShaderProgramCodeGenerator::emit_compare(Instruction const& instruction, std::string& code) {
    auto mask = write_destination(instruction, code);
    auto selector_mask = mask.value_or(WriteMask{});
    auto const& condition = instruction.in_registers[0];
    if (mask && mask->component_count != 1) {
        if (mask->component_count < 1) {
            return;
        }
        code.push_back('=');
        if (instruction.saturate) {
            code.append("clamp(");
        }
        code.append("mix(");
        write_source(instruction.in_registers[2], selector_mask, code);
        code.push_back(',');
        write_source(instruction.in_registers[1], selector_mask, code);
        if (condition.sign >= 0) {
            code.append(",lessThan(");
            write_source(condition, selector_mask, code);
            if (selector_mask.component_count == 4) {
                code.append(", vec4(0.0))");
            } else if (selector_mask.component_count == 3) {
                code.append(", vec3(0.0))");
            } else if (selector_mask.component_count == 2) {
                code.append(", vec2(0.0))");
            }
        } else {
            auto positive = condition.positive_copy();
            code.append(",greaterThan(");
            write_source(positive, selector_mask, code);
            auto suffix = static_cast<std::uint32_t>(selector_mask.component_count - 2);
            if (suffix <= 2) {
                code.append(ZERO_VECTOR_SUFFIXES[suffix]);
            }
        }
        code.push_back(')');
        if (instruction.saturate) {
            code.append(", 0.0, 1.0)");
        }
        code.append(";\n");
        return;
    }
    code.push_back('=');
    if (instruction.saturate) {
        code.append("clamp(");
    }
    code.append("(");
    if (condition.sign >= 0) {
        write_source(condition, selector_mask, code);
        code.append(" < 0.0) ? ");
    } else {
        auto positive = condition.positive_copy();
        write_source(positive, selector_mask, code);
        code.append(" > 0.0) ? ");
    }
    write_source(instruction.in_registers[1], selector_mask, code);
    code.append(" : ");
    write_source(instruction.in_registers[2], selector_mask, code);
    if (instruction.saturate) {
        code.append(", 0.0, 1.0)");
    }
    code.append(";\n");
}

void GLSLLowLevelShaderProgramCodeGenerator::emit_kill(Instruction const& instruction, std::string& code) {
    auto const& source = instruction.in_registers[0];
    auto const& swizzle = source.swizzle;
    auto first = swizzle[0];
    if (first == 0) {
        code.append("if (any(lessThan(");
        write_register_name(source, code);
        code.push_back('.');
        code.push_back('x');
        append_component(code, 2);
        append_component(code, 3);
        code.append(", vec3(0.0)))) discard;\n");
        return;
    }
    std::array<std::uint8_t, 3> unique{};
    std::int32_t count = 1;
    if (!(first == swizzle[1] && first == swizzle[2] && first == swizzle[3])) {
        unique[0] = first;
        if (first != swizzle[1]) {
            unique[1] = swizzle[1];
            count = 2;
        }
        if (swizzle[2] != unique[0] && (count == 1 || swizzle[2] != unique[1])) {
            unique[static_cast<std::size_t>(count)] = swizzle[2];
            ++count;
        }
    }
    if (count == 3) {
        code.append("if (any(lessThan(");
        write_register_name(source, code);
        code.push_back('.');
        append_component(code, unique[0]);
        append_component(code, unique[1]);
        append_component(code, unique[2]);
        code.append(", vec3(0.0)))) discard;\n");
        return;
    }
    if (count == 2) {
        code.append("if (any(lessThan(");
        write_register_name(source, code);
        code.push_back('.');
        append_component(code, unique[0]);
        append_component(code, unique[1]);
        code.append(", vec2(0.0)))) discard;\n");
        return;
    }
    code.append("if (");
    write_register_name(source, code);
    code.push_back('.');
    append_component(code, first);
    code.append(" < 0) discard;\n");
}

void GLSLLowLevelShaderProgramCodeGenerator::emit_distance(Instruction const& instruction, std::string& code) {
    code.append("{ // DST...\n    vec2 tmp0 = ");
    write_source(instruction.in_registers[0], {.component_count = 2, .components = {0, 1, 1, 0}}, code);
    code.append(";\n    vec2 tmp1 = ");
    write_source(instruction.in_registers[1], {.component_count = 2, .components = {0, 0, 1, 1}}, code);
    code.append(";\n    ");
    auto mask = write_destination(instruction, code);
    auto const components = mask ? mask->components : std::array<std::uint8_t, 4>{};
    auto component_count = mask ? mask->component_count : 4;
    code.push_back('=');
    append_vector_constructor(code, component_count);
    append_component_list(code, components, {"1.0", "tmp0[0] * tmp1[0]", "tmp0[1]", "tmp1[1]"});
    if (component_count >= 2) {
        code.push_back(')');
    }
    code.append(";\n  } //...DST\n");
}

void GLSLLowLevelShaderProgramCodeGenerator::emit_cross_product(Instruction const& instruction, std::string& code) {
    constexpr WriteMask SOURCE_MASK = {.component_count = 3, .components = {1, 1, 1, 0}};
    auto destination_mask = instruction.destination_mask;
    std::int32_t component_count = 4;
    if (destination_mask != 0) {
        component_count = (destination_mask & 1) + (destination_mask >> 1 & 1) + (destination_mask >> 2 & 1) + (destination_mask >> 3 & 1);
    }
    if (component_count == 4) {
        write_destination(instruction, code);
        code.append("=vec4(");
        if (instruction.saturate) {
            code.append("clamp(");
        }
        code.append("cross(");
        write_source(instruction.in_registers[0], SOURCE_MASK, code);
        code.push_back(',');
        write_source(instruction.in_registers[1], SOURCE_MASK, code);
        code.push_back(')');
        if (instruction.saturate) {
            code.append(",0.0,1.0)");
        }
        code.append(", 0.0); //XPD\n");
        return;
    }
    if (component_count == 3 && (destination_mask & 8) == 0) {
        write_destination(instruction, code);
        code.push_back('=');
        if (instruction.saturate) {
            code.append("clamp(");
        }
        code.append("cross(");
        write_source(instruction.in_registers[0], SOURCE_MASK, code);
        code.push_back(',');
        write_source(instruction.in_registers[1], SOURCE_MASK, code);
        code.push_back(')');
        if (instruction.saturate) {
            code.append(", 0.0, 1.0)");
        }
        code.append("; //XPD\n");
        return;
    }
    code.append("{ // XPD...\n    vec3 tmp = ");
    if (instruction.saturate) {
        code.append("clamp(");
    }
    code.append("cross(");
    write_source(instruction.in_registers[0], SOURCE_MASK, code);
    code.push_back(',');
    write_source(instruction.in_registers[1], SOURCE_MASK, code);
    code.push_back(')');
    if (instruction.saturate) {
        code.append(", 0.0, 1.0)");
    }
    code.append(";\n    ");
    write_destination(instruction, code);
    code.push_back('=');
    if (component_count == 2) {
        code.append("vec2(");
    } else if (component_count == 3) {
        code.append("vec3(");
    }
    std::array<std::uint8_t, 4> components{};
    for (std::size_t component = 0; component < components.size(); ++component) {
        components[component] = static_cast<std::uint8_t>(destination_mask >> component & 1);
    }
    append_component_list(code, components, {"tmp.x", "tmp.y", "tmp.z", "0.0"});
    if (component_count >= 2) {
        code.push_back(')');
    }
    code.append(";\n  }  // ...XPD\n");
}

void GLSLLowLevelShaderProgramCodeGenerator::emit_minimum(Instruction const& instruction, std::string& code) {
    auto mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    code.push_back('=');
    if (instruction.saturate) {
        code.append("clamp(");
    }
    code.append("min(");
    write_source(instruction.in_registers[0], *mask, code);
    code.push_back(',');
    write_source(instruction.in_registers[1], *mask, code);
    code.push_back(')');
    if (instruction.saturate) {
        code.append(",0.0,1.0)");
    }
    code.append(";\n");
}

void GLSLLowLevelShaderProgramCodeGenerator::emit_maximum(Instruction const& instruction, std::string& code) {
    auto mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    code.push_back('=');
    if (instruction.saturate) {
        code.append("clamp(");
    }
    code.append("max(");
    write_source(instruction.in_registers[0], *mask, code);
    code.push_back(',');
    write_source(instruction.in_registers[1], *mask, code);
    code.push_back(')');
    if (instruction.saturate) {
        code.append(", 0.0, 1.0)");
    }
    code.append(";\n");
}

void GLSLLowLevelShaderProgramCodeGenerator::emit_power(Instruction const& instruction, std::string& code) {
    auto mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    code.push_back('=');
    if (instruction.saturate) {
        code.append("clamp(");
    }
    code.append("pow(");
    write_source(instruction.in_registers[0], *mask, code);
    code.push_back(',');
    write_source(instruction.in_registers[1], *mask, code);
    code.push_back(')');
    if (instruction.saturate) {
        code.append(", 0.0, 1.0)");
    }
    code.append(";\n");
}

void GLSLLowLevelShaderProgramCodeGenerator::emit_texture_level(Instruction const& instruction, std::string& code) {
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
    auto type = sampler->type;
    code.append("=textureLod(");
    code.append(sampler->name);
    code.push_back(',');
    std::uint8_t cube = type == VariableType::sampler_cube ? 1 : 0;
    WriteMask coordinate_mask = {.component_count = 2 + cube, .components = {1, 1, cube, 0}};
    auto const& coordinate = instruction.in_registers[1];
    write_source(coordinate, coordinate_mask, code);
    code.push_back(',');
    write_source(coordinate, {.component_count = 1, .components = {0, 0, 0, 1}}, code);
    code.push_back(')');
    mask->append_selected_components(code);
    code.append(";\n");
}

void GLSLLowLevelShaderProgramCodeGenerator::emit_texel_fetch(Instruction const& instruction, std::string& code) {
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
    code.append("),0)");
    mask->append_selected_components(code);
    code.append(";\n");
}

void GLSLLowLevelShaderProgramCodeGenerator::emit_linear_interpolation(Instruction const& instruction, std::string& code) {
    auto mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    code.push_back('=');
    if (instruction.saturate) {
        code.append("clamp(");
    }
    code.append("mix(");
    write_source(instruction.in_registers[2], *mask, code);
    code.push_back(',');
    write_source(instruction.in_registers[1], *mask, code);
    code.push_back(',');
    write_source(instruction.in_registers[0], *mask, code);
    code.push_back(')');
    if (instruction.saturate) {
        code.append(",0.0,1.0)");
    }
    code.append(";\n");
}

void GLSLLowLevelShaderProgramCodeGenerator::emit_mix(Instruction const& instruction, std::string& code) {
    auto mask = write_destination(instruction, code);
    if (!mask || mask->component_count < 1) {
        return;
    }
    code.push_back('=');
    if (instruction.saturate) {
        code.append("clamp(");
    }
    code.append("mix(");
    write_source(instruction.in_registers[0], *mask, code);
    code.push_back(',');
    write_source(instruction.in_registers[1], *mask, code);
    code.push_back(',');
    write_source(instruction.in_registers[2], *mask, code);
    code.push_back(')');
    if (instruction.saturate) {
        code.append(",0.0,1.0)");
    }
    code.append(";\n");
}

char const* GLSLLowLevelShaderProgramCodeGenerator::declare_group_item(ProgramParameterBinding type, std::int32_t parameter_index, std::int32_t vector_count,
                                                                       ShaderUniformGroup& group, std::int32_t& start_index) {
    ASSERT(vector_count > 0);
    auto const* name = group.name.c_str();
    auto const parameter_end = static_cast<std::int32_t>(static_cast<std::uint32_t>(vector_count) + static_cast<std::uint32_t>(parameter_index));
    for (auto const& item : group.items) {
        if (item.type != type) {
            continue;
        }
        if (item.parameter_index == parameter_index && item.vector_count == vector_count) {
            start_index = item.uniform_array_start_index;
            return name;
        }
        auto const item_end = static_cast<std::int32_t>(static_cast<std::uint32_t>(item.vector_count) + static_cast<std::uint32_t>(item.parameter_index));
        auto const starts_inside = item.parameter_index >= parameter_index && item.parameter_index < parameter_end;
        auto const covers_start = item.parameter_index <= parameter_index && item_end > parameter_index;
        if (starts_inside || covers_start) {
            report_error_message("Overlapped declration of env params");
            return nullptr;
        }
    }
    start_index = group.total_vector_count;
    group.total_vector_count = static_cast<std::int32_t>(static_cast<std::uint32_t>(group.total_vector_count) + static_cast<std::uint32_t>(vector_count));
    group.items.push_back({.type = type,
                           .parameter_index = parameter_index,
                           .vector_count = vector_count,
                           .uniform_array_start_index = start_index});
    return name;
}
}
