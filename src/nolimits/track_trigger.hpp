#pragma once

#include "engine/entity.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/track_trigger_listener.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
struct NLTrackTrigger;
struct TrackTriggerPoint;
struct NLTrain;

struct NLTrackTrigger : engine::Entity {
    NLTrackTrigger();
    ~NLTrackTrigger() override;
    void const* query_interface(void const* identifier) const override;
    bool name(std::string* path) override;

    std::vector<TrackTriggerListener*> listeners;
    std::uint32_t inside_trains = 0;
    std::uint32_t entered_trains = 0;
    std::uint32_t left_trains = 0;
    std::int32_t sound_group_index = -1;
    float sound_variation_scale = 1.0f;
    TrackTriggerPoint* point = nullptr;
    std::string trigger_name;

    void add_listener(TrackTriggerListener* listener);

    std::string const& name() const {
        return trigger_name;
    }

    std::string& name() {
        return trigger_name;
    }
    void erase_last_listener(TrackTriggerListener* listener);
    void reset_train_counts();
};

enum class TriggerType {
    none = 0,
    unlock_spinning = 1,
    lock_spinning = 2,
    unlock_swinging = 3,
    lock_swinging = 4,
    reset_time_comb = 5,
};

std::array<TrackTriggerListener*, 4> track_trigger_type_listeners();

struct BaseTrack::TempTrackTrigger : NLTrackTrigger {
    explicit TempTrackTrigger(double new_position) : position(new_position) {}

    double position = 0;
};

}
