#pragma once

#include "engine/flags.hpp"
#include "engine/lowlevelshader/constant_vector.hpp"
#include "engine/lowlevelshader/low_level_shader_expression.hpp"
#include "engine/lowlevelshader/low_level_shader_program.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace engine::lowlevelshader {

char const* empty_identifier();

enum class ValueType : std::uint8_t {
    none = 0,
    void_value = 1,
    vector4 = 2,
    scalar = 3,
    address = 4,
    invalid = 5,
    constant_expression = 6,
    ms_fetch = 7,
    repeat_count = 8,
    sampler_2d = 9,
    sampler_cube = 10,
    sampler_shadow = 11,
    sampler_2d_ms = 12,
};

std::array<char const*, 12> const& value_type_names();
char const* invalid_value_type_name();
char const* value_type_name(ValueType type);

}

namespace engine::lowlevelshader::parser {

struct RegisterIndex {
    char const* identifier = empty_identifier();
    char const* component = empty_identifier();
    std::int32_t offset = 0;
};

struct SourceExpression {
    std::int32_t sign = 0;
    char const* identifier = empty_identifier();
    std::array<std::uint8_t, 4> swizzle{};
    RegisterIndex index;
    ConstantVector constant{0.0f};
    std::int32_t array_index = 0;
    bool indexed = false;
    bool constant_expression = false;
};

enum class ParameterQualifier : std::uint32_t {
    constant = 0x1,
    in = 0x2,
    out = 0x4,
    level_zero = 0x8,
};
}

template <>
inline constexpr bool is_flag_enum<engine::lowlevelshader::parser::ParameterQualifier> = true;

namespace engine::lowlevelshader::parser {

struct VariableDeclaration {
    ValueType type = ValueType::void_value;
    char const* name = empty_identifier();
    ParameterQualifier leading_qualifiers{};
    ParameterQualifier trailing_qualifiers{};
};

enum class DestinationSpecial : std::uint8_t {
    none = 0,
    function_return = 1,
    void_value = 2,
};

struct BindingRange {
    std::int32_t first = 0;
    std::int32_t last = 0;
    bool indexed = false;
    bool ranged = false;
};

enum class BindingIndexShape : std::int32_t {
    none = 0,
    first_single = 0x1,
    second_single = 0x2,
    third_single = 0x4,
    fourth_single = 0x8,
    first_range = 0x10,
    second_range = 0x20,
    third_range = 0x40,
    fourth_range = 0x80,
};

struct ParameterDeclaration {
    std::string name;
    bool array = false;
    std::int32_t count = 0;
};

struct OutputBinding {
    std::array<char const*, 4> parts{};
    bool centroid = false;
    bool no_perspective = false;
    std::int32_t index = 0;
    bool indexed = false;
};

}

namespace engine::lowlevelshader {

struct Operand {
    parser::ParserLocation location;
    std::int32_t sign = 0;
    char const* identifier = nullptr;
    std::array<std::uint8_t, 4> swizzle{};
    parser::RegisterIndex index;
    std::int32_t array_index = -1;
    bool indexed = false;

    void log_empty(char const* message) const;
};

struct Destination {
    parser::ParserLocation location;
    char const* identifier = nullptr;
    std::uint8_t mask = 0;
};

enum class StatementKind : std::uint8_t {
    instruction = 0,
    function_call = 1,
    function_return = 2,
    push_frame = 3,
    declare_temporary = 4,
    declare_address = 5,
    pop_frame = 6,
};

struct Statement {
    char const* name = nullptr;
    bool saturate = false;
    Destination destination;
    std::array<Operand, 16> operands;
    Opcode opcode = Opcode::none;
    StatementKind kind{};
    parser::ParserLocation location;
    std::int32_t operand_count = 0;

    Statement(parser::ParserLocation const& location, StatementKind kind, std::int32_t operand_count);
};

struct ArgumentRequirement {
    char const* name = nullptr;
    ValueType type{};
    bool readable = false;
    bool writable = false;
    bool sampler_flag = false;
};

struct TypeDescription {
    ValueType type{};
    bool readable = false;
    bool writable = false;
    bool sampler_flag = false;
};

struct DetectedType {
    double value = 0;
    TypeDescription description;
};

struct ExtraConst {
    std::array<float, 4> values{};
    std::array<std::uint8_t, 4> used{};
};

struct GlobalConst {
    char const* name = nullptr;
    double value = 0;
};

enum class LocalRegisterKind : std::uint8_t {
    temporary = 0,
    address = 1,
    constant = 2,
    frame = 3,
};

struct LocalRegister {
    char const* name = nullptr;
    std::int32_t index = -1;
    LocalRegisterKind kind{};
    double value = 0;
};

struct FunctionParameter {
    char const* name = nullptr;
    ValueType type{};
    parser::ParameterQualifier qualifiers{};
};

struct CustomFunction {
    std::vector<Statement> statements;
    std::vector<FunctionParameter> custom_function_params;
    char const* name = nullptr;
    ValueType return_type{};
    bool has_return = false;
};

}

namespace engine::lowlevelshader {

struct LowLevelShaderParser;

struct RegisterCounters {
    std::uint32_t temporaries = 0;
    std::uint32_t addresses = 0;
};

}
