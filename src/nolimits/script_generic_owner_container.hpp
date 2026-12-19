#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/nlvm/vm_state.hpp"
#include "engine/ref_object.hpp"

#include <cstddef>
#include <cstdint>
#include <typeinfo>
#include <vector>

namespace nolimits {
struct ScriptGenericOwnerContainer : engine::RefObject {
    ~ScriptGenericOwnerContainer() override;

    std::vector<engine::IntrusivePointer<engine::RefObject>> owned;
    std::uint64_t added_count = 0;

    void add(engine::RefObject* object);
    static void acquire(engine::IntrusivePointer<ScriptGenericOwnerContainer>& container, engine::nlvm::VMState* const& state, std::uint32_t const& owner);
};

std::uint32_t const& script_generic_owner_container_native_type();
}
