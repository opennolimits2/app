#pragma once

#include "engine/moving_mesh_object.hpp"

#include <cstdint>
#include <vector>

namespace engine {

struct ProgMeshInstance;
struct ViewState;

struct ProgMeshNodeObject : MovingMeshObject {
    ProgMeshNodeObject(Node* node, RefObject* source, GameObjectFlag const* node_flags, MovingObject* new_parent);
    ~ProgMeshNodeObject() override;
    std::int32_t select_level_of_detail(ViewState const& view) const override;
    void render(ViewState const* view, std::int32_t level_of_detail) override;

    std::vector<std::int32_t> sub_object_indices;
    ProgMeshInstance* instance = nullptr;
};

}
