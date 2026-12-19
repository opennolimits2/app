#include "engine/shader_core.hpp"

namespace engine {
bool ShaderCoreSwizzle::is_identity() const {
    return components[0] == ShaderComponent::x && components[1] == ShaderComponent::y && components[2] == ShaderComponent::z &&
           components[3] == ShaderComponent::w;
}

bool ShaderCoreSwizzle::is_alpha_broadcast() const {
    return components[1] == components[0] && components[2] == components[1] && components[1] == ShaderComponent::w &&
           components[3] == ShaderComponent::w;
}

ShaderCoreSwizzle::ShaderCoreSwizzle(ShaderComponent component) : components{component, component, component, component} {}

ShaderCoreSwizzle::ShaderCoreSwizzle(ShaderComponent first, ShaderComponent second, ShaderComponent third, ShaderComponent fourth)
    : components{first, second, third, fourth} {}

bool ShaderCoreSwizzle::is_scalar() const {
    return components[1] == components[0] && components[2] == components[1] && components[3] == components[1];
}
}
