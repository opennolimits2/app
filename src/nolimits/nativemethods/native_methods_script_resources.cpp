#include "nolimits/nativemethods/script_resource_map.hpp"

#include "engine/intrusive_pointer.hpp"
#include "nolimits/final_render_model_loading.hpp"
#include "nolimits/nativemethods/native_methods.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <string>

namespace nolimits::nativemethods::com::nolimitscoaster {

namespace Script_ {

namespace {

constexpr std::uint32_t RESOURCE_IDENTIFIER_ARGUMENT = 1;

}

}

void script_intern_get_resource_path_for_id(VMState* state) {
    auto const self = state->native_get_this_reference();
    auto const identifier = state->native_get_reference_argument(Script_::RESOURCE_IDENTIFIER_ARGUMENT);
    engine::nlvm::ProtectedReference result;
    if (identifier.handle != 0) {
        engine::StringW key;
        state->native_get_string(identifier.handle, &key);
        if (key.size() != 0) {
            auto const resources = state->native_acquire_native_object(&script_resource_map_native_type(), self.handle);
            if (resources.get() != nullptr) {
                auto const* const map = dynamic_cast<Script_::ScriptResourceMap const*>(resources.get());
                if (map != nullptr) {
                    if (auto const found = map->resources.find(key); found != map->resources.end()) {
                        result = state->native_create_string_from_utf8(found->second.text);
                    }
                }
            }
        }
    }
    state->native_return_reference(result);
}

void script_intern_get_resources_from_state(VMState* state) {
    auto const handle = state->native_pop_reference();
    if (state->resources.empty()) {
        return;
    }
    auto* const map = new Script_::ScriptResourceMap;
    engine::IntrusivePointer<engine::RefObject> const owner{map};
    auto const& source = state->resources;
    if (&map->resources != &source) {
        map->resources.insert(source.begin(), source.end());
    }
    state->native_attach_native_object(&script_resource_map_native_type(), handle, map);
}

}
