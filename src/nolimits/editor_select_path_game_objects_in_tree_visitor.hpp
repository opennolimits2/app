#pragma once

#include "engine/frustum.hpp"
#include "engine/game_object.hpp"
#include "engine/octree_iterator.hpp"
#include "nolimits/pick_object.hpp"

#include <vector>

namespace nolimits {
struct EditorSelectPathGameObjectsInTreeVisitor : engine::OctreeIterator {
    std::vector<engine::GameObject*> objects;

    EditorSelectPathGameObjectsInTreeVisitor();
    ~EditorSelectPathGameObjectsInTreeVisitor() override;
    EditorSelectPathGameObjectsInTreeVisitor(EditorSelectPathGameObjectsInTreeVisitor const&) = delete;
    EditorSelectPathGameObjectsInTreeVisitor& operator=(EditorSelectPathGameObjectsInTreeVisitor const&) = delete;

    bool accepts(engine::GameObject* object) override;
    void apply(engine::GameObject* object) override;
};
}
