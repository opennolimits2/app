#pragma once

#include "engine/nlvm/method_info.hpp"

namespace engine::nlvm {
struct ConstructorDescriptorLess {
    bool operator()(MethodInfo* const& left, MethodInfo* const& right) const;
};
}
