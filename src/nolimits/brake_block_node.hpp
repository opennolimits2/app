#pragma once

#include "nolimits/block_system.hpp"
#include "nolimits/station.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_trigger_listener.hpp"
#include "nolimits/track_trigger_point.hpp"

#include <cstdint>

namespace nolimits {
struct BlockNode;

struct BrakeBlockNode : BlockNode, private TrackTriggerListener {
    using BlockNode::BlockNode;
    ~BrakeBlockNode() override;
    void activate(BlockMode new_mode) override;
    void update(float time_step) override;
    void set_mode(BlockMode new_mode) override;
    bool request_enter_from_previous(NLTrain* entering_train, BlockVisits& visits, BlockNode* previous, bool query_only) override;
    bool request_enter_from_next(NLTrain* entering_train, BlockVisits& visits, BlockNode* next, bool query_only) override;
    void cancel_approach(BlockVisits& visits, BlockNode* caller) override;
    void deactivate() override;
    bool control_state(std::int32_t control) override;
    void train_entered(NLTrackTrigger const* trigger, NLTrain* passing_train) override;

    engine::IntrusivePointer<TrackTriggerPoint> trigger_point;
    NLTrain* train = nullptr;
    float waited_time = 0;
    bool next_block_is_itself = false;
};
}
