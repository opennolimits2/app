#include "nolimits/special_track_connection.hpp"

#include "nolimits/base_track.hpp"
#include "nolimits/track_trigger.hpp"

namespace nolimits {
bool SpecialTrackConnection::is_selected() const {
    return connection_selected && track != nullptr;
}
}
