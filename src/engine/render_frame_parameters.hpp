#pragma once

#include "engine/flags.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {
enum class RenderFrameFlag : std::uint8_t {
    without_gui = 0x1,
    cube_map_position = 0x2,
    pixel_centered = 0x4,
    own_clear_color = 0x8,
    stereo = 0x10,
    head_mounted = 0x20,
};
}

template <>
inline constexpr bool is_flag_enum<engine::RenderFrameFlag> = true;

namespace engine {
enum class CubeFace : std::uint8_t {
    none = 0,
    first_right = 1,
    first_left = 2,
    first_down = 3,
    first_up = 4,
    first_front = 5,
    first_back = 6,
    right = 7,
    left = 8,
    down = 9,
    up = 10,
    front = 11,
    back = 12,
};

inline constexpr std::array<CubeFace, 6> FIRST_CUBE_FACES = {CubeFace::first_right, CubeFace::first_left,  CubeFace::first_down,
                                                             CubeFace::first_up,    CubeFace::first_front, CubeFace::first_back};

struct RenderFrameParameters {
    gui::Rect viewport;
    Vector2<float> sample_offset;
    std::uint32_t object_mask = UINT32_MAX;
    std::uint32_t render_flags = 0xffffdfff;
    CubeFace cube_face = CubeFace::none;
    RenderFrameFlag frame_flags = {};
    std::uint8_t sample_index = 0xff;
    std::uint8_t sample_identifier = 0;
    std::uint32_t clear_color = 0xff000000;
    Vector3<float> cube_map_position;
};
}
