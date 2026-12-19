#pragma once

#include "engine/entity.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/edit_object_level_of_detail_mesh.hpp"

namespace engine {
struct JobState;
}

namespace nolimits {
struct EditorGizmoMesh {
    engine::IntrusivePointer<EditObjectLevelOfDetailMesh> mesh;
};

engine::IntrusivePointer<engine::Entity>& editor_selection_pick_entity_slot();
}
