#include "engine/lowlevelshader/low_level_shader_program.hpp"

#include <cstdint>

namespace engine::lowlevelshader {

void LowLevelShaderProgram::clear() {
    type = {};
    options = static_cast<std::uint16_t>(options & 0xf800);
    attributes.clear();
    constants.clear();
    parameters.clear();
    outputs.clear();
    temporaries.clear();
    address_registers.clear();
    samplers.clear();
    instructions.clear();
    source_path.clear();
}

}
