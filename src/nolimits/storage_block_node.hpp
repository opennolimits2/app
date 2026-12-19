#pragma once

#include "nolimits/block_node_with_section.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/station.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_trigger_listener.hpp"
#include "nolimits/track_trigger_point.hpp"

#include <cstdint>

namespace nolimits {
struct BlockNode;

struct StorageBlockNode : BlockNodeWithSection, private TrackTriggerListener {
    using BlockNodeWithSection::BlockNodeWithSection;
    ~StorageBlockNode() override;
    void activate(BlockMode new_mode) override;
    void update(float time_step) override;
    void set_mode(BlockMode new_mode) override;
    bool request_enter_from_previous(NLTrain* entering_train, BlockVisits& visits, BlockNode* previous, bool query_only) override;
    bool request_enter_from_next(NLTrain* entering_train, BlockVisits& visits, BlockNode* next, bool query_only) override;
    void cancel_approach(BlockVisits& visits, BlockNode* caller) override;
    void deactivate() override;
    bool control_state(std::int32_t control) override;
    void train_entered(NLTrackTrigger const* trigger, NLTrain* passing_train) override;

    engine::IntrusivePointer<TrackTriggerPoint> start_trigger_point;
    engine::IntrusivePointer<TrackTriggerPoint> end_trigger_point;
    NLTrain* train = nullptr;
    bool next_block_is_itself = false;
    bool previous_block_is_itself = false;
};
}
