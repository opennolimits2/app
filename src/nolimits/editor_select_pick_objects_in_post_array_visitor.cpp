#include "nolimits/editor_select_pick_objects_in_post_array_visitor.hpp"

#include "engine/game_object.hpp"
#include "nolimits/edit_object_bounds_message.hpp"
#include "nolimits/edit_object_draw_object.hpp"
#include "nolimits/registered_object.hpp"

namespace nolimits {
EditorSelectPickObjectsInPostArrayVisitor::EditorSelectPickObjectsInPostArrayVisitor(engine::ViewState const* new_view_state,
                                                                                         engine::Frustum const* new_frustum)
    : view_state(new_view_state),
      frustum(new_frustum),
      indices(),
      first_object(nullptr),
      first_index(-1) {
}

EditorSelectPickObjectsInPostArrayVisitor::~EditorSelectPickObjectsInPostArrayVisitor() = default;

bool EditorSelectPickObjectsInPostArrayVisitor::accepts(engine::GameObject*) {
    return true;
}

void EditorSelectPickObjectsInPostArrayVisitor::collect(engine::ViewState const* collect_view_state, engine::Frustum const* collect_frustum) {
    bool inside = false;
    EditObjectBoundsMessage message(collect_view_state);
    auto const& unordered = unordered_object_registry();
    for (auto const& object : unordered) {
        engine::GameObject* const game_object = object.get();
        if (game_object->handle_message(&message) && message.bounds.contains(collect_frustum, &inside)) {
            apply(game_object);
        }
    }
    auto const& ordered = ordered_object_registry();
    for (auto const& object : ordered) {
        engine::GameObject* const game_object = object.get();
        if (game_object->handle_message(&message) && message.bounds.contains(collect_frustum, &inside)) {
            apply(game_object);
        }
    }
}
}
