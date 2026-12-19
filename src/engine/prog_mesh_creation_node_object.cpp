#include "engine/prog_mesh_creation_node_object.hpp"

#include "engine/prog_mesh_object.hpp"
#include "engine/render_object.hpp"
#include "engine/render_submission.hpp"
#include "engine/render_view.hpp"
#include "engine/vertex_input_layout.hpp"
#include "engine/view_state.hpp"

#include <cstdint>

namespace engine {

ProgMeshCreationNodeObject::ProgMeshCreationNodeObject(ProgMeshGroup* source_group, Node* node, GameObjectFlag const* node_flags, MovingObject* new_parent)
    : MovingMeshObject(node_flags, nullptr, new_parent), group(source_group) {
    auto const* const owner = node->owner.get();
    if (owner != nullptr) {
        minimum_visible_distance = owner->minimum_distance;
        maximum_visible_distance = owner->maximum_distance;
    } else {
        minimum_visible_distance = 0;
        maximum_visible_distance = 0;
    }
    set_node(node, nullptr);
}

ProgMeshCreationNodeObject::~ProgMeshCreationNodeObject() = default;

std::int32_t ProgMeshCreationNodeObject::select_level_of_detail(ViewState const&) const {
    return 0;
}

void ProgMeshCreationNodeObject::render(ViewState const* view, std::int32_t) {
    auto* const object = group->object;
    if (outside_visible_distance(*view, *object)) {
        return;
    }
    object->update_level_of_detail(*view);
    current_render_objects = {this, this};
    for (auto* const sub_object : group->sub_objects) {
        auto* const layout = sub_object->source->entry.get();
        for (auto& face : sub_object->faces) {
            if (face.removed) {
                continue;
            }
            IndexList const list = {.indices = face.vertices.data(), .count = 3};
            submit_index_list(layout, &list, nullptr, 0);
        }
    }
    finish_object_render();
}
}
