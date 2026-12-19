#include "nolimits/editor_select_pick_objects_in_post_array_visitor.hpp"

#include "engine/game_object.hpp"
#include "engine/standard_mesh.hpp"
#include "nolimits/edit_object_draw_object.hpp"
#include "nolimits/edit_object_pick_object_message.hpp"
#include "nolimits/edit_object_visible_indices_message.hpp"
#include "nolimits/editor_select_path_game_objects_in_tree_visitor.hpp"
#include "nolimits/editor_select_pick_objects_in_tree_visitor.hpp"
#include "nolimits/pick_change_flags.hpp"

#include <atomic>

namespace nolimits {
namespace {

template <typename Visitor>
void select_object_picks(Visitor* visitor, engine::GameObject* object, bool test_collision_geometry) {
    EditObjectPickObjectMessage message;
    if (!object->handle_message(&message)) {
        return;
    }
    auto* const pick = static_cast<PickObject*>(message.pick_object);
    if (pick == nullptr) {
        return;
    }
    auto const render_layers = visitor->view_state->render_layer_mask;
    auto const modification = pick->modification_flags();
    if ((modification.flags & render_layers) == 0) {
        return;
    }
    if (test_collision_geometry) {
        auto* const geometry = object->collision_geometry.get();
        if (geometry != nullptr) {
            if (!has_flag(object->flags, engine::GameObjectFlag::identity_world)) {
                if (!object->inverse_world_valid.load(std::memory_order_acquire)) {
                    object->update_inverse_world();
                }
                engine::Frustum local_frustum;
                visitor->frustum->transform_into(object->inverse_world, local_frustum);
                if (!geometry->overlaps_frustum(&local_frustum)) {
                    return;
                }
            } else if (!geometry->overlaps_frustum(visitor->frustum)) {
                return;
            }
        }
    }
    auto const changes = [visitor, pick](std::int64_t index) {
        if (pick->pick_selected(index) != visitor->deselects) {
            return false;
        }
        return visitor->includes_locked || !pick->pick_locked();
    };
    EditObjectVisibleIndicesMessage visible_indices(visitor->frustum, visitor->view_state->render_layer_mask, &visitor->indices);
    if (object->handle_message(&visible_indices)) {
        for (auto const index : visitor->indices) {
            if (!changes(index)) {
                continue;
            }
            pick->set_pick_selected(!visitor->deselects, index);
            if (visitor->first_object == nullptr) {
                visitor->first_object = pick;
                visitor->first_index = index;
            }
        }
        return;
    }
    if (!changes(0)) {
        return;
    }
    pick->set_pick_selected(!visitor->deselects, 0);
    if (visitor->first_object == nullptr) {
        visitor->first_object = pick;
        visitor->first_index = 0;
    }
}
}

void EditorSelectPickObjectsInTreeVisitor::apply(engine::GameObject* object) {
    select_object_picks(this, object, true);
}

void EditorSelectPickObjectsInPostArrayVisitor::apply(engine::GameObject* object) {
    select_object_picks(this, object, false);
}
}
