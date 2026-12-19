#pragma once

#include "engine/flags.hpp"
#include "engine/lowlevelshader/argument_list.hpp"
#include "engine/lowlevelshader/attribute_binding.hpp"
#include "engine/lowlevelshader/constant_vector.hpp"
#include "engine/lowlevelshader/destination_expression.hpp"
#include "engine/lowlevelshader/local_frame.hpp"
#include "engine/lowlevelshader/low_level_shader_expression.hpp"
#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"
#include "engine/lowlevelshader/low_level_shader_program.hpp"
#include "engine/lowlevelshader/parameter_binding.hpp"
#include "engine/lowlevelshader/pre_flight_sub_const.hpp"
#include "engine/lowlevelshader/resolved_register.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace engine::lowlevelshader {
struct ParserTools : parser::ConstantEvaluationContext {
    LowLevelShaderProgram* program = nullptr;
    std::unique_ptr<CustomFunction> cur_function;
    std::unique_ptr<LocalFrame> local_frame;
    std::vector<std::unique_ptr<CustomFunction>> custom_functions;
    std::vector<char const*> global_temps;
    std::vector<char const*> global_address_regs;
    std::vector<GlobalConst> global_consts;
    std::vector<ExtraConst> extra_consts;
    std::array<std::int32_t, 4> repeat_counts{-1, -1, -1, -1};
    std::int32_t if_depth = 0;
    bool in_repeat = false;
    bool is_fragment_program = false;
    bool is_vertex_program = false;

    ParserTools(LowLevelShaderProgram* program, LowLevelShaderParser* parser);
    ~ParserTools();
    void report_error(parser::ParserLocation const& location, char const* format, ...) const;
    void record_error(parser::ParserLocation const& location, char const* message) const;
    void declare_option(parser::ParserLocation const& location, char const* const& name) const;
    bool is_identifier_declared(parser::ParserLocation const& location, char const* const& name) const;
    DetectedType detect_type(parser::ParserLocation const& location, char const* const& identifier, std::array<std::uint8_t, 4> const& swizzle) const;
    DetectedType detect_expression_type(parser::ParserLocation const& location, parser::SourceExpression const& expression) const;
    bool evaluate_constant(parser::ParserLocation const& location, char const* const& identifier, double* value) const;
    void declare_global_variable(parser::ParserLocation const& location, parser::VariableDeclaration const& declaration);
    void declare_global_const(parser::ParserLocation const& location, char const* const& name, double value);
    void declare_global_constant_vector(parser::ParserLocation const& location, parser::VariableDeclaration const& declaration,
                                        parser::ConstantVector const& constant);
    void declare_output(parser::ParserLocation const& location, char const* const& name, parser::OutputBinding const& binding);
    void push_block_frame(parser::ParserLocation const& location);
    void pop_block_frame(parser::ParserLocation const& location);
    void declare_local_variable(parser::ParserLocation const& location, parser::VariableDeclaration const& declaration);
    void declare_local_const(parser::ParserLocation const& location, char const* const& name, double value);
    void allocate_extra_consts(std::vector<PreFlightSubConst>& constants);
    static void add_pre_flight_constant(std::vector<PreFlightSubConst>* constants, parser::ConstantVector const& constant);
    static bool is_replicated(std::array<std::uint8_t, 4> const& swizzle) {
        return swizzle[0] == swizzle[3] && swizzle[0] == swizzle[2] && swizzle[0] == swizzle[1];
    }
    void find_extra_const(std::vector<PreFlightSubConst> const& constants, parser::ConstantVector const& constant,
                          std::array<std::uint8_t, 4> const& swizzle, char const** identifier, std::array<std::uint8_t, 4>* result) const;
    bool check_scalar(parser::ParserLocation const& location, std::array<std::uint8_t, 4> const& swizzle, bool scalar_required,
                      bool constant_scalar) const;
    bool check_cross_product_mask(parser::ParserLocation const& location, parser::DestinationExpression const& destination) const;
    bool check_return_state(parser::ParserLocation const& location, parser::DestinationExpression const& destination, bool void_result) const;
    bool check_argument(parser::ParserLocation const& location, FunctionParameter const& parameter, DetectedType detected,
                        parser::SourceExpression const& expression, ArgumentRequirement* requirement) const;
    bool resolve_source_operand(parser::ParserLocation const& location, ArgumentRequirement const& requirement,
                                std::vector<PreFlightSubConst> const& constants, parser::SourceExpression const& expression, Operand* operand) const;
    bool resolve_destination(parser::ParserLocation const& location, parser::DestinationExpression const& destination, ValueType return_type,
                             Destination* result) const;
    void collect_expression_constant(parser::ParserLocation const& location, std::vector<PreFlightSubConst>& constants,
                                     parser::SourceExpression const& expression) const;
    void compile_return(parser::ParserLocation const& location, parser::SourceExpression const& expression);
    void compile_move(parser::ParserLocation const& location, parser::DestinationExpression const& destination, parser::SourceExpression const& source);
    void compile_instruction(parser::ParserLocation const& location, Opcode opcode, parser::DestinationExpression const& destination,
                             std::array<parser::SourceExpression const*, 3> const& sources, std::array<bool, 3> const& scalars,
                             std::int32_t count, bool saturate);
    void compile_one_operand(parser::ParserLocation const& location, Opcode opcode, parser::DestinationExpression const& destination,
                             parser::SourceExpression const& source, bool saturate, bool scalar);
    void compile_two_operands(parser::ParserLocation const& location, Opcode opcode, parser::DestinationExpression const& destination,
                              parser::SourceExpression const& first, parser::SourceExpression const& second, bool saturate,
                              bool first_scalar, bool second_scalar);
    void compile_three_operands(parser::ParserLocation const& location, Opcode opcode, parser::DestinationExpression const& destination,
                                parser::SourceExpression const& first, parser::SourceExpression const& second, parser::SourceExpression const& third,
                                bool saturate, bool first_scalar, bool second_scalar, bool third_scalar);
    void compile_multiply_add(parser::ParserLocation const& location, bool subtract, parser::DestinationExpression const& destination,
                              parser::SourceExpression const& first, parser::SourceExpression const& second, parser::SourceExpression const& third);
    bool collect_extra_consts(parser::ParserLocation const& location, std::vector<PreFlightSubConst>* constants, parser::SourceExpression const* first,
                              parser::SourceExpression const* second, parser::SourceExpression const* third);
    void compile_break(parser::ParserLocation const& location);
    void begin_repeat(parser::ParserLocation const& location, std::uint32_t count, char const* const* register_name);
    void end_repeat(parser::ParserLocation const& location);
    void begin_if(parser::ParserLocation const& location, parser::SourceExpression const& left, std::uint8_t comparison,
                  parser::SourceExpression const& right);
    void begin_else(parser::ParserLocation const& location);
    void end_if(parser::ParserLocation const& location);
    void describe_binding(bool braces, parser::ParameterBinding const& binding, std::string& text) const;
    void declare_parameter(parser::ParserLocation const& location, char const* const& name, parser::ParameterBinding const& binding);
    void declare_array_parameter(parser::ParserLocation const& location, char const* const& name, bool array, std::int32_t count,
                                 parser::ParameterBinding const& binding);
    void declare_loop_parameter(parser::ParserLocation const& location, char const* const& name, parser::ParameterBinding const& binding);
    void resolve_parameter_binding(parser::ParserLocation const& location, parser::ParameterBinding const& binding,
                                   parser::ParameterDeclaration const& declaration);
    void declare_function_parameter(parser::ParserLocation const& location, parser::VariableDeclaration const& declaration);
    void begin_function(parser::ParserLocation const& location, parser::VariableDeclaration const& declaration);
    void end_function();
    void compile_texture_lookup(parser::ParserLocation const& location, parser::DestinationExpression const& destination, char const* const& function_name,
                                std::array<parser::SourceExpression const*, 16> const& arguments, std::int32_t argument_count);
    void compile_function_call(parser::ParserLocation const& location, parser::DestinationExpression const& destination, char const* const& function_name,
                               parser::ArgumentList const& arguments);
    void declare_attribute(parser::ParserLocation const& location, char const* const& name, parser::AttributeBinding const& binding);
    void declare_sampler(parser::ParserLocation const& location, parser::VariableDeclaration const& declaration, char const* const& binding,
                         std::int32_t index);
    void compile_program();
    bool compile_function(CustomFunction const& function, char const* const* return_name, std::uint8_t return_type, std::uint8_t return_mask,
                          std::int32_t argument_count, ResolvedRegister const* arguments, RegisterCounters* counters);
    bool resolve_register(parser::ParserLocation const& location, char const* const& identifier, std::array<std::uint8_t, 4> const& swizzle,
                          parser::RegisterIndex const* index, CustomFunction const& function, LocalFrame const& frame, RegisterCounters counters,
                          std::int32_t argument_count, ResolvedRegister const* arguments, ResolvedRegister* result) const;
    void resolve_index_register(LocalFrame const& frame, RegisterCounters counters, Register* operand) const;
    bool check_instructions();
    void initialize_outputs();
    void append_constants(std::size_t from, std::size_t to);
    char const* interned_name(char const* format, std::uint32_t number) const;

private:
    static constexpr std::size_t NAME_BUFFER_SIZE = 100;

    static std::array<char, NAME_BUFFER_SIZE> format_name(char const* format, std::uint32_t number);
    static void append_register_names(std::vector<std::string>& names, char const* format, std::uint32_t count);
    template <typename Instruction, std::size_t count>
    static Instruction const* find_instruction(std::array<Instruction, count> const& instructions, char const* name);
    static ArgumentRequirement requirement_with(ValueType type);
    static Statement call_statement(parser::ParserLocation const& location, Opcode opcode, std::int32_t operand_count);
};
}
