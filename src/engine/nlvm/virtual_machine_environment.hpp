#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/nlvm/class_file_cache.hpp"
#include "engine/nlvm/vm_native_method.hpp"
#include "engine/nlvm/vm_native_method_run_function.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine::nlvm {
struct VMNativeMethodRunFunction;

struct VirtualMachineEnvironment {
    explicit VirtualMachineEnvironment(ClassFileCache* cache);
    VirtualMachineEnvironment(VirtualMachineEnvironment const&) = delete;
    VirtualMachineEnvironment& operator=(VirtualMachineEnvironment const&) = delete;
    virtual ~VirtualMachineEnvironment();

    VirtualMachine* virtual_machine = nullptr;
    std::unique_ptr<VMNativeMethod> first;
    std::vector<IntrusivePointer<NativeMethodObject>> call_flags;
    IntrusivePointer<ClassFileCache> class_file_cache;

    VMNativeMethod* find(char const* class_name, char const* method_name, char const* signature, std::uint32_t flags) const;
    void report_unlinked(std::string const& class_name) const;
    VMNativeMethodRunFunction& register_native(std::shared_ptr<std::string> const& class_name, char const* method_name, char const* signature,
                                               bool is_static, bool has_stack_words, std::uint32_t stack_words, NativeMethodObject* call_flag,
                                               void const* native_data, MethodInvoker invoke);
    void register_entry(std::shared_ptr<std::string> const& class_name, char const* method_name, char const* signature, bool is_static,
                        std::unique_ptr<VMNativeMethod>& entry);
    void register_native_function(std::shared_ptr<std::string> const& class_name, char const* method_name, char const* signature, bool is_static,
                                  NativeFunction function);
    void register_native_function_in_frame(std::shared_ptr<std::string> const& class_name, char const* method_name, char const* signature,
                                           bool is_static, NativeFunction function, std::uint32_t stack_words);
    void register_lang_natives();
};
}
