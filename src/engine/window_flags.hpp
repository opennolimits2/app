#pragma once

#include <cstdint>

namespace engine {

struct WindowFlags {
    static constexpr std::uint32_t resizable = 0x2;
    static constexpr std::uint32_t depth_buffer = 0x4;
    static constexpr std::uint32_t stencil_buffer = 0x8;
    static constexpr std::uint32_t deep_depth_buffer = 0x20;
    static constexpr std::uint32_t default_placement = 0x80;
};

}
