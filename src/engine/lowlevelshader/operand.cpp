#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"

#include "engine/log_function.hpp"
#include "engine/lowlevelshader/low_level_shader_parser.hpp"

namespace engine::lowlevelshader {
void Operand::log_empty(char const* message) const {
    if (identifier == empty_identifier()) {
        leveled_log()(LogLevel::warning, "%s\n", message);
    }
}
}
