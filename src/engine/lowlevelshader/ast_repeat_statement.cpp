#include "engine/lowlevelshader/ast_repeat_statement.hpp"

#include "engine/lowlevelshader/ast_statement.hpp"
#include "engine/lowlevelshader/low_level_shader_parser.hpp"

#include <cstdint>

namespace engine::lowlevelshader::parser {
void ASTRepeatStatement::execute(ParserTools* tools) const {
    tools->begin_repeat(location, static_cast<std::uint32_t>(count), count == -1 ? &register_name : nullptr);
    if (body != nullptr) {
        body->execute(tools);
    }
    tools->end_repeat(location);
}
}
