#include "nolimits/nativemethods/native_methods.hpp"

#include "engine/entity.hpp"
#include "engine/spin_lock.hpp"
#include "nolimits/play.hpp"
#include "nolimits/interaction_object.hpp"
#include "nolimits/main.hpp"
#include "nolimits/script_generic_owner_container.hpp"
#include "nolimits/various_types.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
engine::SpinLock& render_object_natives_lock() {
    static engine::SpinLock lock;
    return lock;
}
}

namespace nolimits::nativemethods::com::nolimitscoaster {

namespace {

using engine::nlvm::NativeField;

constexpr float MINIMUM_RADIUS = 0.01f;
constexpr float MAXIMUM_RADIUS = 10.0f;
constexpr std::size_t TRANSLATION_COLUMN = 3;

struct SpinLockGuard {
    engine::SpinLock& lock;

    SpinLockGuard() : lock(render_object_natives_lock()) {
        lock.lock();
    }

    ~SpinLockGuard() {
        lock.unlock();
    }

    SpinLockGuard(SpinLockGuard const&) = delete;
    SpinLockGuard& operator=(SpinLockGuard const&) = delete;
};

NLInteractionObject* resolve_interaction_object(InteractionObject const& native, VMState* state, std::uint32_t handle) {
    auto const entity = state->native_get_int_field(handle, &native.entity);
    return static_cast<NLInteractionObject*>(
        resolve_native_object(state, static_cast<std::uint32_t>(entity), interaction_object_interface_identifier()));
}

template <auto object_member>
void set_flag_field(VMState* state, RuntimeMethod const* method, NativeField InteractionObject::*field) {
    state->native_method = method;
    auto const& native = method->native_object<InteractionObject>();
    auto const value = state->native_pop_int();
    auto const self = state->native_pop_reference();
    auto* const object = resolve_interaction_object(native, state, self);
    if (object == nullptr) {
        state->native_method = nullptr;
        return;
    }
    auto const new_value = value != 0;
    SpinLockGuard const guard;
    if (new_value != object->*object_member) {
        object->*object_member = new_value;
        state->native_set_bool_field(self, &(native.*field), new_value);
    }
    state->native_method = nullptr;
}

}

void interaction_object_set_enabled(VMState* state, RuntimeMethod const* method) {
    set_flag_field<&NLInteractionObject::enabled>(state, method, &InteractionObject::enabled);
}

void interaction_object_set_active(VMState* state, RuntimeMethod const* method) {
    set_flag_field<&NLInteractionObject::active>(state, method, &InteractionObject::active);
}

void interaction_object_set_position(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    engine::nlvm::NativeContext const context{.state = state};
    auto const& native = method->native_object<InteractionObject>();
    auto const position = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    if (position == 0) {
        engine::nlvm::throw_illegal_argument_exception(&context, "pos is null");
    }
    auto* const object = resolve_interaction_object(native, state, self);
    if (object == nullptr) {
        state->native_method = nullptr;
        return;
    }
    auto const components = state->object_field<engine::Vector3<float>>(position, native.vector3f_fields.x.word);
    SpinLockGuard const guard;
    object->transformation.rows[0][TRANSLATION_COLUMN] = components.x;
    object->transformation.rows[1][TRANSLATION_COLUMN] = components.y;
    object->transformation.rows[2][TRANSLATION_COLUMN] = components.z;
    state->native_method = nullptr;
}

void interaction_object_set_process_action_events_when_disabled(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<InteractionObject>();
    auto const value = state->native_pop_int();
    auto* const object = resolve_interaction_object(native, state, state->native_pop_reference());
    if (object == nullptr) {
        state->native_method = nullptr;
        return;
    }
    SpinLockGuard const guard;
    object->process_action_events_when_disabled = value != 0;
    state->native_method = nullptr;
}

void interaction_object_set_radius(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<InteractionObject>();
    auto const requested = state->native_pop_float();
    auto const self = state->native_pop_reference();
    if (requested != requested) {
        state->native_method = nullptr;
        return;
    }
    auto* const object = resolve_interaction_object(native, state, self);
    if (object == nullptr) {
        state->native_method = nullptr;
        return;
    }
    auto const limited = requested < MAXIMUM_RADIUS ? requested : MAXIMUM_RADIUS;
    auto const radius = requested > MINIMUM_RADIUS ? limited : MINIMUM_RADIUS;
    SpinLockGuard const guard;
    object->radius = radius;
    object->radius_squared = radius * radius;
    state->native_method = nullptr;
}

void interaction_object_is_cursor_hovering(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<InteractionObject>();
    std::int32_t hovering = 0;
    if (auto const* const object = resolve_interaction_object(native, state, state->native_pop_reference()); object != nullptr) {
        SpinLockGuard const guard;
        hovering = object->is_cursor_hovering() ? 1 : 0;
    }
    state->native_push_int(hovering);
    state->native_method = nullptr;
}

void interaction_object_intern_may_have_action_events(VMState* state) {
    state->native_push_int(pointed_trigger_count != 0 ? 1 : 0);
}

void interaction_object_intern_consume_action_event(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const entity = state->native_pop_int();
    std::int32_t consumed = 0;
    if (pointed_trigger_count != 0) {
        if (auto* const object = static_cast<NLInteractionObject*>(
                resolve_native_object(state, static_cast<std::uint32_t>(entity), interaction_object_interface_identifier()));
            object != nullptr) {
            SpinLockGuard const guard;
            consumed = object->consume_action_event() ? 1 : 0;
        }
    }
    state->native_push_int(consumed);
    state->native_method = nullptr;
}

void interaction_object_intern_create_interaction_object(VMState* state) {
    auto const type = state->native_pop_int();
    auto const owner = static_cast<std::uint32_t>(state->native_pop_reference());
    if (type != static_cast<std::int32_t>(InteractionObjectType::sphere)) {
        engine::nlvm::NativeContext const context = {.state = state};
        engine::nlvm::throw_illegal_argument_exception(&context, "unknown type parameter");
    }
    std::int32_t entity = 0;
    if (Play::instance() != nullptr && owner != 0) {
        engine::IntrusivePointer<ScriptGenericOwnerContainer> container;
        ScriptGenericOwnerContainer::acquire(container, state, owner);
        auto const object = create_interaction_object(InteractionObjectType::sphere);
        entity = object->entity_id;
        container->add(object.get());
    }
    state->native_push_int(entity);
}

}
