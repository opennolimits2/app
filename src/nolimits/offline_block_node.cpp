#include "nolimits/offline_block_node.hpp"

#include "nolimits/block_system.hpp"

namespace nolimits {
void OfflineBlockNode::activate(BlockMode new_mode) {
    mode = new_mode;
    set_mode(new_mode);
}

void OfflineBlockNode::update(float) {
}

void OfflineBlockNode::set_mode(BlockMode new_mode) {
    mode = new_mode;
    state = new_mode == BlockMode::full_manual ? BlockState::full_manual_mode : BlockState::offline;
}
}
