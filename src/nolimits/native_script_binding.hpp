#pragma once

#include "engine/nlvm/protected_reference.hpp"
#include "engine/nlvm/virtual_machine.hpp"
#include "engine/nlvm/virtual_machine_environment.hpp"
#include "engine/nlvm/vm_state.hpp"

#include <cstdint>
#include <memory>

namespace nolimits {
struct NativeScriptBinding {
    engine::nlvm::ProtectedReference reference;
    engine::IntrusivePointer<engine::nlvm::VMState> bound_state;
    engine::IntrusivePointer<engine::nlvm::VMState> owner_state;
    std::int32_t entity_id = 0;

    ~NativeScriptBinding();

    static std::unique_ptr<NativeScriptBinding> create(engine::nlvm::VMState* owner, char const* class_name, engine::nlvm::ProtectedReference const& reference,
                                                       std::int32_t entity_id);
};
}
