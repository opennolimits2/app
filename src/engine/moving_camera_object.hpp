#pragma once

#include "engine/matrix.hpp"
#include "engine/moving_object.hpp"
#include "engine/node.hpp"

#include <cstdint>

namespace engine {

struct MovingCameraObject : MovingObject {
    MovingCameraObject(GameObjectFlag const* construction_flags, Model* new_model, MovingObject* new_parent);
    bool set_animation_time(double time) override;
    void const* identifier() const override;

    IntrusivePointer<Node> camera_node;
    Matrix4x3rm<float> camera_matrix = Matrix4x3rm<float>::identity();

    void set_node(Node* node);
};

}
