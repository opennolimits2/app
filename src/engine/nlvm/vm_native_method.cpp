#include "engine/nlvm/vm_native_method.hpp"

#include "engine/nlvm/vm_native_full_run_method.hpp"
#include "engine/nlvm/vm_native_method_run_function.hpp"
#include "engine/nlvm/vm_native_stack_run_method.hpp"

#include <map>
#include <utility>

namespace engine::nlvm {
void VMNativeMethod::resolve_fields(VirtualMachine*) {
}

VMNativeFullRunMethod* VMNativeMethod::as_full_run_method() {
    return nullptr;
}

VMNativeStackRunMethod* VMNativeMethod::as_stack_run_method() {
    return nullptr;
}

VMNativeMethodRunFunction* VMNativeMethod::as_run_function() {
    return nullptr;
}

VMNativeMethod::~VMNativeMethod() {
    while (next != nullptr) {
        auto head = std::move(next);
        next = std::move(head->next);
    }
}
}
