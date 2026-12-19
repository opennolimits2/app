#include "engine/lowlevelshader/argument_list.hpp"

#include "engine/lowlevelshader/low_level_shader_parser.hpp"
#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"

#include <cstddef>

namespace engine::lowlevelshader::parser {
void ArgumentList::add(SourceExpression const& expression) {
    auto const index = count;
    if (index > 0xf) {
        overflow = true;
        return;
    }
    count = index + 1;
    arguments[static_cast<std::size_t>(index)] = expression;
}
}
