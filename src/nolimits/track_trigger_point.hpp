#pragma once

#include "engine/entity.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_trigger_listener.hpp"

#include <string>

namespace nolimits {
struct NLTrackTrigger;
struct TrackTriggerPoint;

struct TrackTriggerPoint : TrackPoint {
    using engine::Entity::name;

    TrackTriggerPoint(double vertex_span_position, TriggerType type);
    ~TrackTriggerPoint() override;
    PickChangeFlags modification_flags() const override;
    TrackTriggerPoint* as_track_trigger_point() override;

    std::string point_name;
    engine::IntrusivePointer<NLTrackTrigger> trigger;
    TriggerType trigger_type = TriggerType::none;

    std::string& name() {
        return point_name;
    }
    void set_trigger_type(TriggerType type);
    void attach(BaseTrack* base_track, TrackTriggerListener* listener);
};
}
