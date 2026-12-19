#include "nolimits/scripted_transfer_block_node.hpp"

#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/scripted_brake_block_node.hpp"
#include "nolimits/section.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/transfer_table_special_track.hpp"

namespace nolimits {
void ScriptedTransferBlockNode::extend_block(BlockNode* target, BlockNode const* origin, BlockNode const* caller) {
    extend_transfer_block(transfer_table, target, origin, caller);
}

void ScriptedTransferBlockNode::reset_ranges(double first_train_length) {
    auto& node = *this;
    BlockNode::reset_ranges(first_train_length);
    if (node.has_block) {
        return;
    }
    node.add_transfer_table_range(transfer_table);
}

void ScriptedTransferBlockNode::propagate_block_extension() {
    auto& node = *this;
    if (!node.has_block) {
        return;
    }
    node.propagate_transfer_extension(transfer_table);
}

ScriptedTransferBlockNode::ScriptedTransferBlockNode(NLSection* new_section, TransferTableSpecialTrack* new_transfer_table, NLCoaster* new_coaster)
    : ScriptedBrakeBlockNode(new_section, nullptr, new_transfer_table, new_coaster, new_section->is_block_capable()),
      transfer_table(new_transfer_table) {
}
}
