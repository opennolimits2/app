#include "nolimits/nativemethods/native_methods.hpp"

#include "engine/nlvm/native_object_initialization.hpp"

namespace nolimits {
namespace {
using namespace engine::nlvm;

using namespace nolimits::nativemethods::com::nolimitscoaster;
}

nativemethods::com::nolimitscoaster::TrackPos::TrackPos() {
    coaster.initialize();
    track_index.initialize();
    position.initialize();
    initialize_native_fields(vector3f_fields);
    initialize_native_fields(matrix_fields);
}
}
