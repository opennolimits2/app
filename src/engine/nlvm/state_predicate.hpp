#pragma once

#include "engine/nlvm/vm_class.hpp"

namespace engine::nlvm {
struct StatePredicate {
    virtual ~StatePredicate() = default;
    virtual bool accepts(VMState* state) = 0;
};
}
