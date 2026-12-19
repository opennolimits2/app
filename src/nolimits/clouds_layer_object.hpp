#pragma once

#include "engine/entity_parameters.hpp"
#include "engine/game_object_message.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/render_moving_object.hpp"

#include <cstdint>

namespace nolimits {
struct CloudsLayerObject : engine::RenderMovingObject {
    CloudsLayerObject(engine::JobState& job, engine::ShaderFlag const* shader_flags, engine::GameObjectFlag const* object_flags, engine::Model* model);
    bool handle_message(void* raw_message) override;

    engine::IntrusivePointer<engine::EntityParameters> parameter_block;
};
}
