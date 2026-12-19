#include "engine/engine_initialization.hpp"
#include "nolimits/nativemethods/native_methods.hpp"

#include "engine/engine.hpp"
#include "engine/system.hpp"
#include "engine/time_service.hpp"
#include "nolimits/final_render_model_loading.hpp"
#include "nolimits/script_entity.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {
engine::nlvm::MethodReference& on_late_update_method() {
    static engine::nlvm::MethodReference method("onLateUpdate", "()V");
    return method;
}
}

namespace nolimits::nativemethods::com::nolimitscoaster {

namespace {

constexpr std::uint32_t ARGUMENT_INDEX = 1;
constexpr std::int32_t YIELD_MILLISECONDS = 1;

ScriptEntity* as_script_entity(engine::RefObject* object) {
    if (object == nullptr) {
        return nullptr;
    }
    return dynamic_cast<ScriptEntity*>(object);
}

std::int32_t positive_argument(VMState* state) {
    auto const value = state->native_get_int_argument(ARGUMENT_INDEX);
    return value > 0 ? value : 0;
}
}

void script_intern_detect_if_on_late_update_is_implemented(VMState* state) {
    auto const handle = state->native_pop_reference();
    std::string class_name;
    state->native_declaring_class_name(handle, &on_late_update_method(), &class_name);
    auto const implemented = class_name != "com/nolimitscoaster/Script";
    state->set_first_mode_blocked(implemented);
    state->native_push_int(implemented ? 1 : 0);
}

void script_resolve_parent_entity_id(VMState* state) {
    state->native_discard_reference();
    auto const reference = state->native_get_native_object(&plugin_vm_state_key);
    auto* const script_entity = as_script_entity(reference.get());
    state->native_push_int(script_entity != nullptr ? script_entity->owner_entity_id : 0);
}

void script_resolve_my_entity_id(VMState* state) {
    state->native_discard_reference();
    auto const reference = state->native_get_native_object(&plugin_vm_state_key);
    auto* const script_entity = as_script_entity(reference.get());
    state->native_push_int(script_entity != nullptr ? script_entity->entity_id : 0);
}

void script_wait_milliseconds(VMState* state) {
    auto const delay = static_cast<std::uint32_t>(positive_argument(state));
    state->native_yield(YIELD_MILLISECONDS, static_cast<std::int32_t>(static_cast<std::uint32_t>(engine::System::milliseconds()) + delay));
}

void script_wait_seconds(VMState* state) {
    auto const delay = static_cast<std::uint32_t>(positive_argument(state));
    state->native_yield(YIELD_MILLISECONDS,
                        static_cast<std::int32_t>(delay * 1000 + static_cast<std::uint32_t>(engine::System::milliseconds())));
}

void script_yield(VMState* state) {
    static_cast<void>(state->native_get_int_argument(ARGUMENT_INDEX));
    state->native_yield(0, 0);
}

void script_intern_get_cur_simulation_tick_sec(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    state->native_push_float(engine::engine_time().step_duration);
    state->native_method = nullptr;
}

void script_wait_until_next_frame(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    state->native_yield(3, 0);
    state->native_method = nullptr;
}

}
