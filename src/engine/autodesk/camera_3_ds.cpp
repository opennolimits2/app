#include "engine/autodesk/autodesk_model.hpp"

#include "engine/autodesk/autodesk_reader.hpp"

namespace engine::autodesk {
Vector3<float> const* Camera_3DS::position_pointer() const {
    return &position;
}

Vector3<float> const* Camera_3DS::target_pointer() const {
    return &target;
}

Camera_3DS const* Camera_3DS::as_camera() const {
    return this;
}
}
