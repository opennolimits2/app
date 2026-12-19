#pragma once

#include "engine/nlvm/ast_object.hpp"
#include "engine/nlvm/local_variable_declaration.hpp"
#include "engine/nlvm/variable_decl_item_list.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <typeinfo>
#include <vector>

namespace engine::nlvm {
struct Compiler;
struct Assembler;

struct LocalVariableDeclaration;

struct CaseEntry {
    std::int32_t value;
    std::int32_t statement_index;
};
}
