#include "nolimits/editor_gizmo_mesh.hpp"

#include "nolimits/pick_object.hpp"

namespace nolimits {

engine::IntrusivePointer<engine::Entity>& editor_selection_pick_entity_slot() {
    static engine::IntrusivePointer<engine::Entity> slot;
    return slot;
}

}
