#include "nolimits/nativemethods/native_methods.hpp"

#include "engine/nlvm/native_object_initialization.hpp"

namespace nolimits {
namespace {
using namespace engine::nlvm;

using namespace nolimits::nativemethods::com::nolimitscoaster;
}

nativemethods::com::nolimitscoaster::Coaster::Coaster() {
    entity.initialize();
    initialize_native_fields(vector3f_fields);
    track_pos_coaster.initialize();
    track_pos_track_index.initialize();
    track_pos_position.initialize();
}
}
