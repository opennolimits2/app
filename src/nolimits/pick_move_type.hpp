#pragma once

#include <cstdint>

namespace nolimits {

enum class PickMoveType {
    none,
    translate_free,
    translate_x,
    translate_y,
    translate_z,
    translate_frame_free,
    translate_frame_x,
    translate_frame_y,
    translate_frame_z,
    rotate_frame_x,
    rotate_frame_y,
    rotate_frame_z,
    rotate_x,
    rotate_y,
    rotate_z,
    rotate_free,
    move_along_heartline,
    move_along_center,
    move_along_beam,
    activate,
};

constexpr bool is_translation_move_type(PickMoveType type) {
    return type >= PickMoveType::translate_free && type <= PickMoveType::translate_frame_z;
}

}
