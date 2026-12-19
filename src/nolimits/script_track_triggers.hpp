#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <typeinfo>
#include <vector>

namespace nolimits {
struct TrackTriggerPoint;

struct ScriptTrackTriggers : engine::RefObject {
    ~ScriptTrackTriggers() override;

    std::vector<engine::IntrusivePointer<TrackTriggerPoint>> triggers;
};
}
