#include "nolimits/scene_object_instance_containers.hpp"

#include "engine/moving_object.hpp"
#include "nolimits/park_read_chunks.hpp"

#include <cstdint>

namespace nolimits {

void set_requested_render_layers(engine::GameObject* object, std::uint32_t layers, engine::EntityMessageDelegateInterface* delegate) {
    object->set_entity_message_delegate(delegate, false);
    if (object->requested_render_layers != layers) {
        object->requested_render_layers = layers;
        object->apply_render_layers();
    }
    for (auto* child = object->first_child.get(); child != nullptr; child = child->next_sibling.get()) {
        set_requested_render_layers(child, layers, delegate);
    }
}
}
