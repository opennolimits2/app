#include "nolimits/final_render_advance_chain_message.hpp"

#include "nolimits/final_render_level_of_detail.hpp"
#include "nolimits/final_render_segment.hpp"

namespace nolimits {
FinalRenderAdvanceChainMessage::FinalRenderAdvanceChainMessage(double distance)
    : EntityMessageUserDefined(engine::GameObjectMessageType::user_defined, final_render_chain_advance_identifier()),
      distance(distance) {
}
}
