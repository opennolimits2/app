#include "nolimits/nativemethods/native_methods.hpp"

#include "nolimits/native_script_binding.hpp"
#include "nolimits/virtual_machine_environment.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <new>
#include <utility>

namespace nolimits::nativemethods::com::nolimitscoaster {

namespace {

constexpr std::int32_t SIMULATOR_ENTITY_ID = 0;

}

void simulator_register_as_frame_listener(VMState* state) {
    auto* const environment = NLVirtualMachineEnvironment::of_machine(state->virtual_machine);
    if (environment == nullptr || environment->binding != nullptr) {
        state->native_return_void();
        return;
    }
    {
        auto const self = state->native_get_this_reference();
        engine::nlvm::ProtectedReference const copy{self};
        environment->binding = NativeScriptBinding::create(state, "com/nolimitscoaster/Simulator", copy, SIMULATOR_ENTITY_ID);
    }
    state->native_return_void();
}

void simulator_unregister_as_frame_listener(VMState* state) {
    if (auto* const environment = NLVirtualMachineEnvironment::of_machine(state->virtual_machine); environment != nullptr) {
        environment->binding.reset();
    }
    state->native_return_void();
}

void coaster_register_as_block_system_controller_listener(VMState* state, RuntimeMethod const* method) {
    state->enter_method_with_frame(method);
    auto const& native = *static_cast<Coaster const*>(method->native_data);
    auto const self = state->native_get_this_reference();
    auto const coaster_entity = state->native_get_int_field(self.handle, &native.entity);
    if (auto* const environment = NLVirtualMachineEnvironment::of_machine(state->virtual_machine); environment != nullptr) {
        SimulationLock const lock;
        auto& bindings = environment->bindings;
        auto registered = false;
        for (auto const& binding : bindings) {
            if (binding->entity_id == coaster_entity) {
                registered = true;
                break;
            }
        }
        if (!registered) {
            engine::nlvm::ProtectedReference const copy{self};
            if (auto binding = NativeScriptBinding::create(state, "com/nolimitscoaster/Coaster", copy, coaster_entity); binding != nullptr) {
                bindings.push_back(std::move(binding));
            }
        }
    }
    state->native_return_void();
}

void coaster_unregister_as_block_system_controller_listener(VMState* state, RuntimeMethod const* method) {
    state->enter_method_with_frame(method);
    auto const& native = *static_cast<Coaster const*>(method->native_data);
    auto const self = state->native_get_this_reference();
    auto const coaster_entity = state->native_get_int_field(self.handle, &native.entity);
    if (auto* const environment = NLVirtualMachineEnvironment::of_machine(state->virtual_machine); environment != nullptr) {
        SimulationLock const lock;
        auto& bindings = environment->bindings;
        for (auto position = bindings.begin(); position != bindings.end(); ++position) {
            if ((*position)->entity_id != coaster_entity) {
                continue;
            }
            bindings.erase(position);
            break;
        }
    }
    state->native_return_void();
}

}
