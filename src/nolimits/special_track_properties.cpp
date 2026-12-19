#include "nolimits/special_track_properties.hpp"

#include "engine/intrusive_pointer.hpp"
#include "nolimits/coaster_commands.hpp"

#include <array>
#include <string>

namespace nolimits {
void SpecialTrackProperties::copy_properties(SpecialTrackProperties const& source) {
    name.assign(source.name);
    position = source.position;
    rotation = source.rotation;
    switch_time = source.switch_time;
    locked = source.locked;
}
}
