#include "nolimits/script_generic_owner_container.hpp"

#include "engine/allege.hpp"
#include "nolimits/final_render_model_loading.hpp"
#include "nolimits/play_frame.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <stdexcept>
#include <utility>

namespace nolimits {

ScriptGenericOwnerContainer::~ScriptGenericOwnerContainer() {
    for (std::uint64_t index = 0; index < added_count; ++index) {
        owned.pop_back();
    }
    if (!owned.empty()) {
        enqueue_pending_effect_callbacks(owned);
    }
}

void ScriptGenericOwnerContainer::add(engine::RefObject* object) {
    ++added_count;
    owned.push_back(engine::IntrusivePointer<engine::RefObject>::retained(object));
}

void ScriptGenericOwnerContainer::acquire(engine::IntrusivePointer<ScriptGenericOwnerContainer>& container, engine::nlvm::VMState* const& state,
                                            std::uint32_t const& owner) {
    auto reference = state->native_acquire_native_object(&script_generic_owner_container_native_type(), owner);
    if (reference.get() == nullptr) {
        auto* const created = new ScriptGenericOwnerContainer;
        reference = engine::IntrusivePointer<engine::RefObject>{created};
        state->native_attach_native_object(&script_generic_owner_container_native_type(), owner, created);
    }
    ScriptGenericOwnerContainer* found = nullptr;
    if (reference.get() != nullptr) {
        found = dynamic_cast<ScriptGenericOwnerContainer*>(reference.get());
    }
    ASSERT(found != nullptr);
    container.reset(static_cast<ScriptGenericOwnerContainer*>(reference.release_ownership()));
}

}
