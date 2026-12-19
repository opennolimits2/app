#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <cstdint>
#include <memory>
#include <string>

namespace engine::nlvm {
struct VMNativeMethodRunFunction;

struct VMNativeMethod {
    VMNativeMethod() = default;
    VMNativeMethod(VMNativeMethod const&) = delete;
    VMNativeMethod& operator=(VMNativeMethod const&) = delete;
    virtual void resolve_fields(VirtualMachine* machine);
    virtual VMNativeFullRunMethod* as_full_run_method();
    virtual VMNativeStackRunMethod* as_stack_run_method();
    virtual VMNativeMethodRunFunction* as_run_function();
    virtual ~VMNativeMethod() = 0;

    std::unique_ptr<VMNativeMethod> next;
    std::shared_ptr<std::string> class_name;
    std::shared_ptr<std::string> method_name;
    std::shared_ptr<std::string> signature;
    std::uint32_t flags = 0;
    bool installed = false;
    bool linked = false;
};

struct VMNativeFullRunMethod;
struct VMNativeStackRunMethod;
}
