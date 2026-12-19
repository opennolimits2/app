#pragma once

#include "nolimits/block_system.hpp"
#include "nolimits/scripted_brake_block_node.hpp"
#include "nolimits/track_position.hpp"
#include "nolimits/track_trigger.hpp"

namespace nolimits {
struct BlockNode;
struct TransferTableSpecialTrack;

struct ScriptedTransferBlockNode : ScriptedBrakeBlockNode {
    ScriptedTransferBlockNode(NLSection* new_section, TransferTableSpecialTrack* new_transfer_table, NLCoaster* new_coaster);
    void extend_block(BlockNode* target, BlockNode const* origin, BlockNode const* caller) override;
    void reset_ranges(double first_train_length) override;
    void propagate_block_extension() override;

    TransferTableSpecialTrack* transfer_table = nullptr;
};
}
