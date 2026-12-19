#pragma once

#include "engine/ref_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {
struct RenderPassState {
    std::array<std::uint8_t, 0xe> values;
};

struct RenderPassObject : RefObject {
    explicit RenderPassObject(RenderPassState const& state);

    RenderPassState state;
};
}
