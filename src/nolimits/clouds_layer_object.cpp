#include "nolimits/clouds_layer_object.hpp"

#include "engine/engine.hpp"
#include "engine/game_object.hpp"
#include "engine/program_environment.hpp"

namespace nolimits {

CloudsLayerObject::CloudsLayerObject(engine::JobState& job, engine::ShaderFlag const* shader_flags, engine::GameObjectFlag const* object_flags,
                                     engine::Model* model)
    : RenderMovingObject(job, shader_flags, object_flags, model) {}

bool CloudsLayerObject::handle_message(void* raw_message) {
    auto* const message = static_cast<engine::EntityMessage*>(raw_message);
    if (message->type == engine::GameObjectMessageType::shader_parameters) {
        auto* const parameters = parameter_block.get();
        static_cast<engine::EntityMessageGetEntityParams*>(message)->parameters = parameters;
        auto const& offset = engine::wind_offset();
        auto& value = parameters->values.front();
        value.x = offset.x;
        value.y = offset.y;
        return true;
    }
    return engine::GameObject::handle_message(message);
}

}
