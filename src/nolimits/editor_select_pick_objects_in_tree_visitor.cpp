#include "nolimits/editor_select_pick_objects_in_tree_visitor.hpp"

#include "engine/game_object.hpp"
#include "nolimits/edit_object_draw_object.hpp"

namespace nolimits {
EditorSelectPickObjectsInTreeVisitor::EditorSelectPickObjectsInTreeVisitor(engine::ViewState const* new_view_state, engine::Frustum const* new_frustum)
    : view_state(new_view_state),
      frustum(new_frustum),
      indices(),
      first_object(nullptr),
      first_index(-1) {
}

EditorSelectPickObjectsInTreeVisitor::~EditorSelectPickObjectsInTreeVisitor() = default;

bool EditorSelectPickObjectsInTreeVisitor::accepts(engine::GameObject*) {
    return true;
}
}
