#include "nolimits/track_trigger.hpp"

#include "engine/entity.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/entity_name_paths.hpp"
#include "nolimits/nativemethods/native_methods.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_trigger_listener.hpp"
#include "nolimits/track_trigger_point.hpp"
#include "nolimits/train.hpp"

#include <algorithm>
#include <iterator>
#include <string>
#include <vector>

namespace nolimits {
void NLTrackTrigger::erase_last_listener(TrackTriggerListener* listener) {
    auto const found = std::find(listeners.rbegin(), listeners.rend(), listener);
    if (found != listeners.rend()) {
        listeners.erase(std::next(found).base());
    }
}

void NLTrackTrigger::reset_train_counts() {
    inside_trains = 0;
    entered_trains = 0;
    left_trains = 0;
}

NLTrackTrigger::NLTrackTrigger() = default;

void NLTrackTrigger::add_listener(TrackTriggerListener* listener) {
    if (std::find(listeners.begin(), listeners.end(), listener) != listeners.end()) {
        return;
    }
    listeners.emplace_back(listener);
}

bool NLTrackTrigger::name(std::string* path) {
    if (point == nullptr) {
        return false;
    }
    if (name().empty()) {
        return false;
    }
    auto* const base_track = point->base_track;
    if (base_track == nullptr) {
        return false;
    }
    auto* const owner = base_track->coaster();
    if (owner == nullptr) {
        return false;
    }
    if (!const_cast<NLCoaster*>(owner)->name(path)) {
        return false;
    }
    path->append("/trigger/");
    path->append(escape_entity_name_component(name()));
    return true;
}

NLTrackTrigger::~NLTrackTrigger() = default;

void const* NLTrackTrigger::query_interface(void const* identifier) const {
    if (identifier == track_trigger_interface()) {
        return this;
    }
    return engine::BaseObject::query_interface(identifier);
}
}
