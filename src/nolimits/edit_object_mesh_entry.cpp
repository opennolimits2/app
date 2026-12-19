#include "nolimits/edit_object_mesh_entry.hpp"

#include "engine/collision_mesh.hpp"
#include "engine/standard_mesh.hpp"
#include "nolimits/edit_object.hpp"
#include "nolimits/edit_object_level_of_detail_mesh.hpp"
#include "nolimits/park_frame.hpp"

#include <array>

namespace nolimits {
engine::StandardMesh* EditObjectMeshEntry::pick_level_of_detail(engine::ViewState const* view_state) const {
    auto* const group = mesh.get();
    if (has_flag(view_state->flags, engine::ViewStateFlag::orthographic)) {
        auto const forced = group->forced_level;
        return (forced == -1 ? group->levels.data() : group->levels.data() + forced)->get();
    }
    if (group->level_distances[0] >= 0.0f) {
        return group->levels[0].get();
    }
    if (group->level_distances[1] >= 0.0f) {
        return group->levels[1].get();
    }
    if (group->level_distances[2] >= 0.0f) {
        return group->levels[2].get();
    }
    return nullptr;
}
}
