#include "engine/nlvm/formal_parameter_list.hpp"

#include "engine/nlvm/ast_object.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"
#include "engine/nlvm/nlvm_expressions.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace engine::nlvm {
std::uint32_t FormalParameterList::parameter_count() const {
    return static_cast<std::uint32_t>(parameters.size());
}

void FormalParameterList::prepend(ASTObject* parameter) {
    parameters.insert(parameters.begin(), parameter);
}

FormalParameterList::~FormalParameterList() = default;
}
