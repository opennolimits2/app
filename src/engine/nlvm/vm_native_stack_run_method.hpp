#pragma once

#include "engine/nlvm/vm_native_method.hpp"
#include "engine/nlvm/vm_state.hpp"

namespace engine::nlvm {
struct VMNativeStackRunMethod : VMNativeMethod {
    VMNativeStackRunMethod* as_stack_run_method() override;
    virtual void run(VMState* state) = 0;
};
}
