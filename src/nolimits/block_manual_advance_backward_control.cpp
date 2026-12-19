#include "nolimits/block_manual_advance_backward_control.hpp"

#include "nolimits/block_ride_control.hpp"
#include "nolimits/coaster.hpp"

namespace nolimits {
BlockManualAdvanceBackwardControl::BlockManualAdvanceBackwardControl(BlockNode* new_node) : BlockRideControl(new_node) {}

BlockManualAdvanceBackwardControl::~BlockManualAdvanceBackwardControl() = default;
}
