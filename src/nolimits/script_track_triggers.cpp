#include "nolimits/script_track_triggers.hpp"

#include "nolimits/base_track.hpp"
#include "nolimits/track_trigger_point.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>

namespace nolimits {
ScriptTrackTriggers::~ScriptTrackTriggers() {
    for (auto const& trigger : triggers) {
        auto* const base_track = trigger->base_track;
        if (base_track == nullptr) {
            continue;
        }
        auto const index = base_track->track_point_index(trigger.get());
        if (index != -1) {
            base_track->remove_track_point(index);
        }
    }
}
}
