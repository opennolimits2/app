#pragma once

#include "engine/lowlevelshader/argument_list.hpp"
#include "engine/lowlevelshader/attribute_binding.hpp"
#include "engine/lowlevelshader/constant_vector.hpp"
#include "engine/lowlevelshader/destination_expression.hpp"
#include "engine/lowlevelshader/parameter_binding.hpp"
#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine::lowlevelshader::parser {

struct ASTBaseObject;

struct Interpolation {
    bool centroid = false;
    bool no_perspective = false;
};

struct ArraySpecification {
    std::int32_t count = 0;
    bool array = false;
};

struct ParserValue {
    std::int32_t integer = 0;
    double number = 0;
    char const* identifier = nullptr;
    ASTBaseObject* node = nullptr;
    ValueType value_type = ValueType::none;
    std::array<std::uint8_t, 4> swizzle{};
    Interpolation interpolation;
    ArraySpecification array_specification;
    BindingRange range;
    RegisterIndex register_index;
    ConstantVector constant;
    SourceExpression source;
    DestinationExpression destination;
    VariableDeclaration declaration;
    ParameterBinding parameter_binding;
    OutputBinding output_binding;
    AttributeBinding attribute_binding;
    ArgumentList arguments;

    template <typename Node>
    Node* node_as() const {
        return static_cast<Node*>(node);
    }
};

}
