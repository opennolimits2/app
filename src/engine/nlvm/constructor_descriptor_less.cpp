#include "engine/nlvm/constructor_descriptor_less.hpp"

namespace engine::nlvm {
bool ConstructorDescriptorLess::operator()(MethodInfo* const& left, MethodInfo* const& right) const {
    return left->descriptor < right->descriptor;
}
}
