#pragma once

#include "engine/nlvm/vm_native_method.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <cstdint>

namespace engine::nlvm {
struct VMNativeFullRunMethod : VMNativeMethod {
    VMNativeFullRunMethod();
    VMNativeFullRunMethod* as_full_run_method() override;
    virtual void run(VMState* state) = 0;

    std::int32_t stack_words = 0;
};
}
