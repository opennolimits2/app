#include "nolimits/nativemethods/native_methods.hpp"

#include "engine/nlvm/native_object_initialization.hpp"

namespace nolimits {
namespace {
using namespace engine::nlvm;

using namespace nolimits::nativemethods::com::nolimitscoaster;
}

nativemethods::com::nolimitscoaster::SpecialTrack::SpecialTrack() {
    special_track_index.initialize();
    coaster.initialize();
    coaster_object.initialize();
    initialize_native_fields(matrix_fields);
}
}
