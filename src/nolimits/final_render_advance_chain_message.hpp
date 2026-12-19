#pragma once

#include "engine/entity_message_user_defined.hpp"

namespace nolimits {
struct FinalRenderAdvanceChainMessage : engine::EntityMessageUserDefined {
    double distance = 0;

    explicit FinalRenderAdvanceChainMessage(double distance);
};
}
