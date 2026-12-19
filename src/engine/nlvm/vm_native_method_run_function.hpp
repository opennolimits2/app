#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/nlvm/vm_native_method.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <cstdint>

namespace engine::nlvm {
struct VMNativeMethodRunFunction;

struct VMNativeMethodRunFunction : VMNativeMethod {
    ~VMNativeMethodRunFunction() override;
    VMNativeMethodRunFunction* as_run_function() override;

    void const* native_data = nullptr;
    NativeFunction native_function = nullptr;
    MethodInvoker invoke = nullptr;
    bool has_stack_words = false;
    std::uint32_t stack_words = 0;
    IntrusivePointer<NativeMethodObject> call_flag;
};
}
