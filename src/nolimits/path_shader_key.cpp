#include "nolimits/path_shader_key.hpp"

#include <utility>

namespace nolimits {
PathShaderKey::PathShaderKey(engine::RefObject* material, engine::ShaderFlag flags)
    : material(engine::IntrusivePointer<engine::RefObject>::retained(material)), flags(flags) {}

bool PathShaderKey::operator<(PathShaderKey const& other) const {
    return std::pair(material.get(), flags) < std::pair(other.material.get(), other.flags);
}
}
