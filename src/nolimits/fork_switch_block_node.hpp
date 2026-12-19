#pragma once

#include "nolimits/block_system.hpp"
#include "nolimits/station.hpp"
#include "nolimits/switch_block_node.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_trigger_listener.hpp"
#include "nolimits/track_trigger_point.hpp"

#include <cstdint>

namespace nolimits {
struct BlockNode;

struct ForkSwitchBlockNode : SwitchBlockNode, private TrackTriggerListener {
    using SwitchBlockNode::SwitchBlockNode;
    void activate(BlockMode new_mode) override;
    void update(float time_step) override;
    void set_mode(BlockMode new_mode) override;
    bool request_enter_from_previous(NLTrain* entering_train, BlockVisits& visits, BlockNode* previous, bool query_only) override;
    bool request_enter_from_next(NLTrain* entering_train, BlockVisits& visits, BlockNode* next, bool query_only) override;
    void cancel_approach(BlockVisits& visits, BlockNode* caller) override;
    void deactivate() override;
    bool triggers_occupied() const override;
    BlockNode* find_next_block(BlockVisits& visits, BlockNode* origin) const override;
    void train_left(NLTrackTrigger const* trigger, NLTrain* leaving_train) override;

    std::int32_t preferred_switch = -1;
    std::int32_t new_preferred_switch = -1;
    NLTrain* train = nullptr;
    engine::IntrusivePointer<TrackTriggerPoint> entry_trigger_point;
    engine::IntrusivePointer<TrackTriggerPoint> first_exit_trigger_point;
    engine::IntrusivePointer<TrackTriggerPoint> second_exit_trigger_point;

private:
    static std::int32_t opposite_switch(std::int32_t state);
};
}
