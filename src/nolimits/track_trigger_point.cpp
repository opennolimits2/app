#include "nolimits/track_trigger_point.hpp"

#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_trigger_listener.hpp"

#include <cstdint>

namespace nolimits {
void TrackTriggerPoint::attach(BaseTrack* base_track, TrackTriggerListener* listener) {
    trigger->add_listener(listener);
    base_track->add_track_point(this);
}

TrackTriggerPoint::~TrackTriggerPoint() {
    trigger->point = nullptr;
}

PickChangeFlags TrackTriggerPoint::modification_flags() const {
    return {.flags = 0x400};
}

TrackTriggerPoint* TrackTriggerPoint::as_track_trigger_point() {
    return this;
}

void TrackTriggerPoint::set_trigger_type(TriggerType type) {
    if (trigger_type == type) {
        return;
    }
    trigger_type = type;
    auto const type_listeners = track_trigger_type_listeners();
    for (auto* const listener : type_listeners) {
        trigger->erase_last_listener(listener);
    }
    auto const index = static_cast<std::uint32_t>(type) - 1;
    if (index > 3) {
        return;
    }
    trigger->add_listener(type_listeners[index]);
}

TrackTriggerPoint::TrackTriggerPoint(double vertex_span_position, TriggerType type) : TrackPoint(vertex_span_position, true) {
    trigger.reset(new NLTrackTrigger());
    trigger->point = this;
    set_trigger_type(type);
}
}
