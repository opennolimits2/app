#include "engine/shader_core.hpp"

#include <array>
#include <cstddef>

namespace engine {
void ShaderCoreOperand::set_constant(std::array<float, 4> const& values) {
    auto const uniform = values[0] == values[1] && values[1] == values[2] && values[2] == values[3];
    index = -1;
    type = uniform ? ShaderCoreRegisterType::constant : ShaderCoreRegisterType::vector_constant;
    swizzle = ShaderCoreSwizzle{};
    constant = values;
}

bool ShaderCoreOperand::is_constant() const {
    return type == ShaderCoreRegisterType::constant || type == ShaderCoreRegisterType::vector_constant;
}

void ShaderCoreOperand::constant_values(std::array<float, 4>& values) const {
    if (type == ShaderCoreRegisterType::constant) {
        values = {constant[0], constant[0], constant[0], constant[0]};
        return;
    }
    if (type != ShaderCoreRegisterType::vector_constant) {
        values = {};
        return;
    }
    for (std::size_t slot = 0; slot < values.size(); ++slot) {
        auto const component = static_cast<std::size_t>(swizzle.components[slot]);
        if (component < constant.size()) {
            values[slot] = constant[component];
        }
    }
}
}
