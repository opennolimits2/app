#pragma once

#include "engine/nlvm/vm_state.hpp"
#include "engine/ref_object.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <typeinfo>

namespace nolimits::nativemethods::com::nolimitscoaster::Script_ {
using ScriptResourceTable = engine::nlvm::ResourceTable;

struct ScriptResourceMap : engine::RefObject {
    ScriptResourceTable resources;
};
}

namespace nolimits::nativemethods::com::nolimitscoaster {
std::uint32_t const& script_resource_map_native_type();
}
