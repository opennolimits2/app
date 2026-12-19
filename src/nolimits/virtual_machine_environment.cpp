#include "nolimits/virtual_machine_environment.hpp"

#include "engine/nlvm/native_object_initialization.hpp"
#include "engine/nlvm/native_registry.hpp"
#include "engine/nlvm/virtual_machine_environment.hpp"
#include "nolimits/nativemethods/native_methods.hpp"

#include <array>

namespace nolimits {
namespace {
using namespace engine::nlvm;

using namespace nolimits::nativemethods::com::nolimitscoaster;
}

NLVirtualMachineEnvironment::NLVirtualMachineEnvironment(engine::nlvm::ClassFileCache* cache) : VirtualMachineEnvironment(cache) {
    register_nolimits_natives();
}

NLVirtualMachineEnvironment* NLVirtualMachineEnvironment::of_machine(engine::nlvm::VirtualMachine const* machine) {
    return dynamic_cast<NLVirtualMachineEnvironment*>(machine->environment.get());
}
}
