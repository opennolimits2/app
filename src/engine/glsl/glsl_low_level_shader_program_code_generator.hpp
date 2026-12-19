#pragma once

#include "engine/glsl/glsl_code_generator.hpp"
#include "engine/glsl/shader_reflection.hpp"
#include "engine/glsl/shader_uniform_group.hpp"
#include "engine/lowlevelshader/instruction.hpp"
#include "engine/lowlevelshader/low_level_shader_program.hpp"
#include "engine/lowlevelshader/low_level_shader_program_code_generator.hpp"
#include "engine/lowlevelshader/register.hpp"
#include "engine/lowlevelshader/write_mask.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace engine::glsl {
struct GLSLLowLevelShaderProgramCodeGenerator : lowlevelshader::LowLevelShaderProgramCodeGenerator {
    std::map<std::string, GLSLVariable> variables;
    std::vector<std::string> declared_names;

    bool generate(GLSLGeneratorOptions const& options, lowlevelshader::LowLevelShaderProgram const& program, std::string& source,
                  ShaderReflection& reflection);
    lowlevelshader::WriteMask write_destination_mask(std::uint8_t mask, std::int32_t component_count, std::string& code) const;
    void write_register_name(lowlevelshader::Register const& source, std::string& code);
    void write_source(lowlevelshader::Register const& source, lowlevelshader::WriteMask const& mask, std::string& code);
    void emit_move(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_add(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_subtract(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_multiply(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_set_greater_equal(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_set_less_than(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_multiply_add(bool fused, lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_reciprocal_square_root(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_reciprocal(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_exponent_base_two(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_logarithm_base_two(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_fraction(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_lighting(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_absolute(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_compare(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_kill(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_distance(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_cross_product(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_dot_product(lowlevelshader::Instruction const& instruction, std::int32_t dimension, std::string& code);
    void emit_minimum(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_maximum(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_power(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_texture_projected(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_texture(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_texture_level(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_texel_fetch_multisample(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_texel_fetch(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_linear_interpolation(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_mix(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_repeat(lowlevelshader::Instruction const& instruction, std::string& code);

    GLSLVariable const* find_variable(std::string const& identifier) const;
    std::optional<lowlevelshader::WriteMask> write_destination(lowlevelshader::Instruction const& instruction, std::string& code);
    char const* declare_group_item(lowlevelshader::ProgramParameterBinding type, std::int32_t parameter_index, std::int32_t vector_count,
                                   ShaderUniformGroup& group, std::int32_t& start_index);

private:
    static bool is_component(std::uint8_t selected);
    static void append_component(std::string& code, std::uint8_t selected);
    template <typename Value>
    static void append_formatted(std::string& code, char const* format, Value value);
    static void append_component_list(std::string& code, std::array<std::uint8_t, 4> const& components, std::array<char const*, 4> const& expressions);
    static void append_vector_constructor(std::string& code, std::int32_t component_count);
};
}
