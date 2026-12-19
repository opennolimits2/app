#include "nolimits/block_manual_advance_forward_control.hpp"

#include "nolimits/block_ride_control.hpp"
#include "nolimits/coaster.hpp"

namespace nolimits {
BlockManualAdvanceForwardControl::BlockManualAdvanceForwardControl(BlockNode* new_node) : BlockRideControl(new_node) {}

BlockManualAdvanceForwardControl::~BlockManualAdvanceForwardControl() = default;
}
