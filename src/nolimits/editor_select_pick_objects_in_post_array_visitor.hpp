#pragma once

#include "engine/frustum.hpp"
#include "engine/game_object.hpp"
#include "engine/octree_iterator.hpp"
#include "engine/view_state.hpp"
#include "nolimits/pick_object.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
struct EditorSelectPickObjectsInPostArrayVisitor : engine::OctreeIterator {
    engine::ViewState const* view_state;
    engine::Frustum const* frustum;
    bool deselects = false;
    bool includes_locked = false;
    std::vector<std::int64_t> indices;
    PickObject* first_object;
    std::int64_t first_index;

    EditorSelectPickObjectsInPostArrayVisitor(engine::ViewState const* new_view_state, engine::Frustum const* new_frustum);
    ~EditorSelectPickObjectsInPostArrayVisitor() override;
    EditorSelectPickObjectsInPostArrayVisitor(EditorSelectPickObjectsInPostArrayVisitor const&) = delete;
    EditorSelectPickObjectsInPostArrayVisitor& operator=(EditorSelectPickObjectsInPostArrayVisitor const&) = delete;

    bool accepts(engine::GameObject* object) override;
    void apply(engine::GameObject* object) override;
    void collect(engine::ViewState const* collect_view_state, engine::Frustum const* collect_frustum);
};
}
