#pragma once

#include "engine/lowlevelshader/argument_list.hpp"
#include "engine/lowlevelshader/attribute_binding.hpp"
#include "engine/lowlevelshader/destination_expression.hpp"
#include "engine/lowlevelshader/low_level_shader_expression.hpp"
#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"
#include "engine/lowlevelshader/parameter_binding.hpp"
#include "engine/lowlevelshader/parser_tools.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <vector>

namespace engine::lowlevelshader::parser {
struct ASTFunctionParameter : ASTBaseObjectWithLocation {
    VariableDeclaration declaration;
};
}
