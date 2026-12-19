#include "nolimits/nativemethods/native_methods.hpp"

#include "engine/nlvm/native_object_initialization.hpp"

namespace nolimits {
namespace {
using namespace engine::nlvm;

using namespace nolimits::nativemethods::com::nolimitscoaster;
}

nativemethods::com::nolimitscoaster::NoLimits::NoLimits() {
    editor.initialize();
    simulator.initialize();
}
}
