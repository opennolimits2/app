#pragma once

#include "engine/nlvm/protected_reference.hpp"
#include "engine/nlvm/virtual_machine.hpp"
#include "engine/nlvm/virtual_machine_environment.hpp"
#include "engine/nlvm/vm_state.hpp"
#include "nolimits/native_script_binding.hpp"

#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {

struct NLVirtualMachineEnvironment : engine::nlvm::VirtualMachineEnvironment {
    explicit NLVirtualMachineEnvironment(engine::nlvm::ClassFileCache* cache);

    std::vector<std::unique_ptr<NativeScriptBinding>> bindings;
    std::unique_ptr<NativeScriptBinding> binding;
    void register_nolimits_natives();
    static NLVirtualMachineEnvironment* of_machine(engine::nlvm::VirtualMachine const* machine);
    void run_callbacks(engine::nlvm::VirtualMachine* machine);
};

}
