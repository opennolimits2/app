#pragma once

#include "engine/moving_mesh_object.hpp"

#include <cstdint>

namespace engine {

struct ProgMeshGroup;
struct ViewState;

struct ProgMeshCreationNodeObject : MovingMeshObject {
    ProgMeshCreationNodeObject(ProgMeshGroup* source_group, Node* node, GameObjectFlag const* node_flags, MovingObject* new_parent);
    ~ProgMeshCreationNodeObject() override;
    std::int32_t select_level_of_detail(ViewState const& view) const override;
    void render(ViewState const* view, std::int32_t level_of_detail) override;

    ProgMeshGroup* group = nullptr;
};

}
