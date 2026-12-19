#include "nolimits/native_script_binding.hpp"

#include "engine/file_system.hpp"
#include "engine/job_state.hpp"
#include "engine/nlvm/protected_reference.hpp"
#include "engine/nlvm/virtual_machine.hpp"
#include "engine/nlvm/vm_state.hpp"
#include "nolimits/park_session.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <utility>

namespace nolimits {
std::unique_ptr<NativeScriptBinding> NativeScriptBinding::create(engine::nlvm::VMState* owner, char const* class_name,
                                                                 engine::nlvm::ProtectedReference const& reference, std::int32_t entity_id) {
    engine::JobState job;
    std::array<bool, 3> const compiler_flags = {false, false, park_package == nullptr};
    auto created = owner->virtual_machine->create_state(&job, &compiler_flags, class_name, engine::application_directory());
    if (created.get() == nullptr) {
        return nullptr;
    }
    auto binding = std::make_unique<NativeScriptBinding>();
    binding->bound_state = std::move(created);
    binding->owner_state = engine::IntrusivePointer<engine::nlvm::VMState>::retained(owner);
    binding->reference.assign(reference);
    binding->entity_id = entity_id;
    return binding;
}

NativeScriptBinding::~NativeScriptBinding() {
    reference.release();
    if (bound_state != nullptr && bound_state->virtual_machine != nullptr) {
        bound_state->virtual_machine->remove_state(bound_state.get());
    }
    bound_state.reset();
}
}
