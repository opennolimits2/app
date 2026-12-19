#pragma once

#include "engine/dx11/hlsl_variable.hpp"
#include "engine/dx11/shader_reflection.hpp"
#include "engine/lowlevelshader/instruction.hpp"
#include "engine/lowlevelshader/low_level_shader_program.hpp"
#include "engine/lowlevelshader/low_level_shader_program_code_generator.hpp"
#include "engine/lowlevelshader/register.hpp"
#include "engine/lowlevelshader/write_mask.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace engine::dx11 {
struct HLSLLowLevelShaderProgramCodeGenerator : lowlevelshader::LowLevelShaderProgramCodeGenerator {
    static constexpr std::int32_t MAX_COLOR_REGISTERS = 31;
    static constexpr std::uint32_t INTERPOLATOR_SLOTS = 32;
    static constexpr std::uint32_t LINKED_VERTEX_OUTPUTS = 0x7fe;
    static constexpr std::uint32_t LINKED_PIXEL_INPUTS = 0x7ff;
    static constexpr std::uint32_t DEPTH_OUTPUT_BIT = 0x80000000;
    static constexpr std::uint16_t DUMP_SOURCE_OPTION = 0x4;

    std::map<std::string, HLSLVariable> variables;
    std::map<std::string, std::string> texture_names;
    std::vector<std::string> declared_names;

    bool generate(std::int32_t max_color_attachments, lowlevelshader::LowLevelShaderProgram const& program, std::string& source,
                  ShaderReflection& reflection);
    void reset();
    bool is_declared(std::string const& name) const;
    void append_float(float value, std::string& code) const;
    lowlevelshader::WriteMask write_destination_mask(std::uint8_t mask, std::string& code) const;
    std::optional<lowlevelshader::WriteMask> write_destination(lowlevelshader::Instruction const& instruction, std::string& code);
    void write_register_name(lowlevelshader::Register const& source, std::string& code);
    void write_source(lowlevelshader::Register const& source, lowlevelshader::WriteMask const& mask, std::string& code);
    void write_condition(lowlevelshader::Instruction const& instruction, char const* comparison, std::string& code);
    void emit_move(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_add(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_subtract(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_multiply(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_set_greater_equal(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_set_less_than(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_multiply_add(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_reciprocal_square_root(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_reciprocal(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_exponent_base_two(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_logarithm_base_two(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_fraction(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_lighting(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_absolute(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_compare(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_kill(lowlevelshader::Instruction const& instruction, std::string& code);
    void emit_discard(std::string& code) const;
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
    void emit_end_repeat(std::string& code) const;
    void emit_else(std::string& code) const;
    void emit_end_if(std::string& code) const;

private:
    HLSLVariable const* find_variable(std::string const& identifier) const;
    std::string const* find_texture_name(std::string const& identifier) const;
    void declare_name(std::string const& name);
    void add_variable(std::string const& key, HLSLVariable variable);
    void add_plain_variable(std::string const& key, std::string const& name);
    bool write_vertex_structures(lowlevelshader::LowLevelShaderProgram const& program, std::string& source, ShaderReflection& reflection);
    bool write_pixel_structures(lowlevelshader::LowLevelShaderProgram const& program, std::int32_t color_register_count, std::string& source,
                                ShaderReflection& reflection);
    void add_pixel_input(lowlevelshader::ProgramAttribute const& attribute, std::string const& name, std::uint32_t slot_bit,
                         ShaderReflection& reflection);
    bool write_state_buffer(std::vector<lowlevelshader::ProgramParameter> const& parameters, std::string& source, ShaderReflection& reflection);
    void add_state_parameter(lowlevelshader::ProgramParameter const& parameter, char const* name, std::int32_t vector_count,
                             ShaderReflection& reflection);
    void write_env_buffer(std::vector<lowlevelshader::ProgramParameter> const& parameters, bool pixel_stage, std::string& source,
                          ShaderReflection& reflection);
    void write_env_parameter(lowlevelshader::ProgramParameter const& parameter, bool pixel_stage, std::int32_t& register_offset, std::string& source,
                             ShaderReflection& reflection);
    void write_env_state_parameter(lowlevelshader::ProgramParameter const& parameter, char const* name, std::int32_t vector_count,
                                   char const* declaration, std::int32_t& register_offset, std::string& source, ShaderReflection& reflection);
    void write_samplers(lowlevelshader::LowLevelShaderProgram const& program, std::string& source, ShaderReflection& reflection);
    void write_constants(lowlevelshader::LowLevelShaderProgram const& program, std::string& source);
    void write_main(lowlevelshader::LowLevelShaderProgram const& program, std::string& source);
    void write_instruction(lowlevelshader::Instruction const& instruction, std::string& source);
    void emit_vector_function(lowlevelshader::Instruction const& instruction, char const* function, std::string& code);
    void emit_binary_function(lowlevelshader::Instruction const& instruction, char const* function, char const* suffix, std::string& code);
    void emit_lerp(lowlevelshader::Instruction const& instruction, std::size_t first, std::size_t third, std::string& code);
    bool find_sampler(lowlevelshader::Register const& sampler_register, HLSLVariable const*& sampler, std::string const*& texture_name);

    static void write_pixel_input_member(std::uint32_t slot, std::string& source);
    static bool is_env_binding(lowlevelshader::ProgramParameterBinding binding);
    static lowlevelshader::WriteMask destination_write_mask(std::uint8_t mask);
    static void append_component(std::int32_t component, std::string& code);
    static void append_vector_constructor(std::int32_t component_count, std::string& code);
    static bool has_vector_constructor(std::int32_t component_count);
    static void append_mask_suffix(lowlevelshader::WriteMask const& mask, std::string& code);
    template <typename... Values>
    static std::string formatted(char const* format, Values... values);
};
}
