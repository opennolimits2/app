#pragma once

#include "nolimits/block_system.hpp"
#include "nolimits/brake_block_node.hpp"
#include "nolimits/station.hpp"
#include "nolimits/track_position.hpp"
#include "nolimits/track_trigger.hpp"

#include <cstdint>

namespace nolimits {
struct BlockNode;
struct TransferTableSpecialTrack;

struct TransferBlockNode : BrakeBlockNode {
    TransferBlockNode(NLSection* new_section, TransferTableSpecialTrack* new_transfer_table, NLCoaster* new_coaster);
    void activate(BlockMode new_mode) override;
    void update(float time_step) override;
    void set_mode(BlockMode new_mode) override;
    bool request_enter_from_previous(NLTrain* entering_train, BlockVisits& visits, BlockNode* previous, bool query_only) override;
    bool request_enter_from_next(NLTrain* entering_train, BlockVisits& visits, BlockNode* next, bool query_only) override;
    bool request_next_enter(NLTrain* entering_train, BlockVisits& visits, bool query_only) override;
    bool request_prev_enter(NLTrain* entering_train, BlockVisits& visits, bool query_only) override;
    void deactivate() override;
    void extend_block(BlockNode* target, BlockNode const* origin, BlockNode const* caller) override;
    void reset_ranges(double first_train_length) override;
    void propagate_block_extension() override;
    BlockNode* find_next_block(BlockVisits& visits, BlockNode* origin) const override;

    TransferTableSpecialTrack* transfer_table = nullptr;
    float drop_phase_time = 0;
    std::int32_t reported_drop_phase = -1;
    DropPhase drop_phase = DropPhase::deciding;
    bool drop_cycle = false;
    bool exit_block_reserved = false;

    void cancel_exit_reservation();
};
}
