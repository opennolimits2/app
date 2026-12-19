#pragma once

#include "engine/engine.hpp"
#include "engine/game_object.hpp"

#include <cstdint>

namespace engine {
struct ShadowReceiverCollector {
    ViewState const* view = nullptr;
    ShadowLightCandidate const* candidates = nullptr;

    void collect(std::int32_t const& index) const;
};
}
