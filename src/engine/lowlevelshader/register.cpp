#include "engine/lowlevelshader/register.hpp"

#include "engine/lowlevelshader/low_level_shader_parser.hpp"
#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"
#include "engine/lowlevelshader/resolved_register.hpp"

#include <array>
#include <string>

namespace engine::lowlevelshader {
Register Register::positive_copy() const {
    auto copy = *this;
    copy.sign = 0;
    return copy;
}

void Register::load_operand(Operand const& operand) {
    sign = operand.sign;
    swizzle = operand.swizzle;
    index_identifier.assign(operand.index.identifier);
    index_component.assign(operand.index.component);
    index_offset = operand.index.offset;
    indexed = operand.indexed;
    index = operand.array_index;
}

void Register::store_resolved(ResolvedRegister const& resolved) {
    identifier.assign(resolved.name);
    type = static_cast<RegisterType>(resolved.type);
    swizzle = resolved.swizzle;
}
}
