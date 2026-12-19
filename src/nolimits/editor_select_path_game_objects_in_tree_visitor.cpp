#include "nolimits/editor_select_path_game_objects_in_tree_visitor.hpp"

#include "engine/game_object.hpp"
#include "nolimits/edit_object_draw_object.hpp"

namespace nolimits {
EditorSelectPathGameObjectsInTreeVisitor::EditorSelectPathGameObjectsInTreeVisitor() : objects() {
}

EditorSelectPathGameObjectsInTreeVisitor::~EditorSelectPathGameObjectsInTreeVisitor() = default;

bool EditorSelectPathGameObjectsInTreeVisitor::accepts(engine::GameObject* object) {
    return (object->requested_render_layers & 0x40000) != 0;
}

void EditorSelectPathGameObjectsInTreeVisitor::apply(engine::GameObject* object) {
    objects.emplace_back(object);
}
}
