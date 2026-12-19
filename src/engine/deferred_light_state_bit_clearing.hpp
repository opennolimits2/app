#pragma once

#include "engine/game_object.hpp"

#include <cstdint>
#include <vector>

namespace engine {
struct DeferredLightStateBitClearing {
    DeferredLightStateBitClearing();
    ~DeferredLightStateBitClearing();
    DeferredLightStateBitClearing(DeferredLightStateBitClearing const&) = delete;
    DeferredLightStateBitClearing& operator=(DeferredLightStateBitClearing const&) = delete;

    std::vector<std::uint64_t> state_bit_words;
    DeferredLightStateBitClearing* previous = nullptr;
};
}
