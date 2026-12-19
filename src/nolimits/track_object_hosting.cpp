#include "engine/entity.hpp"
#include "engine/moving_object.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/track.hpp"

#include <vector>

namespace nolimits {
void append_to_render_entities(std::vector<engine::IntrusivePointer<engine::Entity>>& render_entities, engine::GameObject* object) {
    if (object == nullptr) {
        return;
    }
    render_entities.push_back(engine::IntrusivePointer<engine::Entity>::retained(object));
    object->add_to_octree();
}
}
