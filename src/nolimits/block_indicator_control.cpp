#include "nolimits/block_indicator_control.hpp"

#include "nolimits/block_ride_control.hpp"
#include "nolimits/coaster.hpp"

#include <string>

namespace nolimits {
BlockIndicatorControl::BlockIndicatorControl(char const* new_label, BlockNode* new_node) : BlockRideControl(new_node), label(new_label) {
    sanitize_ride_control_label(label);
}

BlockIndicatorControl::~BlockIndicatorControl() = default;
}
