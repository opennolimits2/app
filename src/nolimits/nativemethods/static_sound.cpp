#include "nolimits/nativemethods/native_methods.hpp"

#include "engine/nlvm/native_field_resolution.hpp"
#include "engine/nlvm/native_object_initialization.hpp"

namespace nolimits::nativemethods::com::nolimitscoaster {
using engine::nlvm::VirtualMachine;

void StaticSound::resolve_fields(VirtualMachine* machine) {
    vector3f_fields.resolve(machine);
}
}

namespace nolimits {
namespace {
using namespace engine::nlvm;

using namespace nolimits::nativemethods::com::nolimitscoaster;
}

nativemethods::com::nolimitscoaster::StaticSound::StaticSound() {
    initialize_native_fields(vector3f_fields);
}
}
