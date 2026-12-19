#include "nolimits/nativemethods/native_methods.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/track_trigger.hpp"

#include <cstdint>
#include <string>

namespace nolimits::nativemethods::com::nolimitscoaster {
void scene_object_get_name(VMState* state, RuntimeMethod const* method) {
    state->enter_method_with_frame(method);
    auto const& native = *static_cast<SceneObject const*>(method->native_data);
    engine::nlvm::ProtectedReference name_reference;
    auto const self = state->native_get_this_reference();
    auto const entity = state->native_get_int_field(self.handle, &native.entity);
    std::string name;
    if (auto const* instance = scene_object_instance_for_entity(state, entity); instance != nullptr) {
        SimulationLock const lock;
        name = instance_name(instance);
    }
    name_reference = state->native_create_string_from_utf8(name);
    state->native_return_reference(name_reference);
}

void track_trigger_get_name(VMState* state, RuntimeMethod const* method) {
    state->enter_method_with_frame(method);
    auto const& native = *static_cast<TrackTrigger const*>(method->native_data);
    engine::nlvm::ProtectedReference name_reference;
    auto const self = state->native_get_this_reference();
    auto const entity = state->native_get_int_field(self.handle, &native.entity);
    auto const* trigger =
        static_cast<NLTrackTrigger const*>(resolve_native_object(state, static_cast<std::uint32_t>(entity), track_trigger_interface()));
    if (trigger != nullptr) {
        SimulationLock const lock;
        name_reference = state->native_create_string_from_utf8(trigger->name());
    }
    state->native_return_reference(name_reference);
}
}
