#include "nolimits/select_multiple_scene_object_instances_pick_object.hpp"

#include <cstdint>

namespace nolimits {
bool SelectMultipleSceneObjectInstancesPickObject::supports_move_type(PickMoveType type, std::uint64_t index) const {
    switch (index + 12) {
        case 0:
            return type == PickMoveType::translate_frame_free;
        case 1:
            return type == PickMoveType::translate_frame_x;
        case 2:
            return type == PickMoveType::translate_frame_y;
        case 3:
            return type == PickMoveType::translate_frame_z;
        case 4:
            return is_translation_move_type(type);
        case 5:
            return type == PickMoveType::translate_x;
        case 6:
            return type == PickMoveType::translate_y;
        case 7:
            return type == PickMoveType::translate_z;
        default:
            return false;
    }
}
}
