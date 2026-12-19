#pragma once

#include "nolimits/block_system.hpp"
#include "nolimits/station.hpp"
#include "nolimits/switch_block_node.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_trigger_listener.hpp"
#include "nolimits/track_trigger_point.hpp"

namespace nolimits {
struct BlockNode;

struct MergeSwitchBlockNode : SwitchBlockNode, private TrackTriggerListener {
    using SwitchBlockNode::SwitchBlockNode;
    void activate(BlockMode new_mode) override;
    void update(float time_step) override;
    void set_mode(BlockMode new_mode) override;
    bool request_enter_from_previous(NLTrain* entering_train, BlockVisits& visits, BlockNode* previous, bool query_only) override;
    bool request_enter_from_next(NLTrain* entering_train, BlockVisits& visits, BlockNode* next, bool query_only) override;
    void cancel_approach(BlockVisits& visits, BlockNode* caller) override;
    bool request_prev_enter(NLTrain* entering_train, BlockVisits& visits, bool query_only) override;
    void deactivate() override;
    bool triggers_occupied() const override;
    BlockNode* find_next_block(BlockVisits& visits, BlockNode* origin) const override;
    void train_left(NLTrackTrigger const* trigger, NLTrain* leaving_train) override;

    NLTrain* train = nullptr;
    BlockNode* reserved_previous = nullptr;
    BlockNode* waiting_previous = nullptr;
    engine::IntrusivePointer<TrackTriggerPoint> first_entry_trigger_point;
    engine::IntrusivePointer<TrackTriggerPoint> second_entry_trigger_point;
    engine::IntrusivePointer<TrackTriggerPoint> exit_trigger_point;
};
}
