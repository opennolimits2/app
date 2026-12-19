#include "engine/prog_mesh_node_object.hpp"

#include "engine/prog_mesh_index_buffer.hpp"
#include "engine/prog_mesh_index_list.hpp"
#include "engine/prog_mesh_instance.hpp"
#include "engine/render_object.hpp"
#include "engine/render_submission.hpp"
#include "engine/render_view.hpp"
#include "engine/view_state.hpp"

#include <cstdint>
#include <new>

namespace engine {
ProgMeshNodeObject::ProgMeshNodeObject(Node* node, RefObject* source, GameObjectFlag const* node_flags, MovingObject* new_parent)
    : MovingMeshObject(node_flags, nullptr, new_parent), instance(static_cast<ProgMeshInstance*>(source)) {
    if (node != nullptr && node->owner != nullptr) {
        auto const* const owner = node->owner.get();
        minimum_visible_distance = owner->minimum_distance;
        maximum_visible_distance = owner->maximum_distance;
    } else {
        minimum_visible_distance = 0;
        maximum_visible_distance = 0;
    }
    set_node(node, nullptr);
}

ProgMeshNodeObject::~ProgMeshNodeObject() = default;

std::int32_t ProgMeshNodeObject::select_level_of_detail(ViewState const&) const {
    return 0;
}

void ProgMeshNodeObject::render(ViewState const* view, std::int32_t) {
    if (outside_visible_distance(*view, *instance)) {
        return;
    }
    auto const* cursor = sub_object_indices.data();
    auto const* const end = sub_object_indices.data() + sub_object_indices.size();
    auto submitted = false;
    if (instance->discrete_levels) {
        if (cursor == end) {
            return;
        }
        auto* const list = instance->select_discrete_render_list(view);
        for (; cursor != end; ++cursor) {
            auto* const buffer = list[static_cast<std::int64_t>(*cursor)].get();
            if (buffer == nullptr) {
                continue;
            }
            if (!submitted) {
                current_render_objects = {this, this};
            }
            submit_index_slice(buffer->layout.get(), &buffer->index_slice, nullptr, 0);
            submitted = true;
        }
    } else {
        auto* const lists = instance->select_continuous_render_list(view);
        if (cursor == end) {
            return;
        }
        for (; cursor != end; ++cursor) {
            auto* const list = lists[static_cast<std::int64_t>(*cursor)].get();
            if (list->index_count == 0) {
                continue;
            }
            if (!submitted) {
                current_render_objects = {this, this};
            }
            IndexList const index_list = {.indices = list->indices.data(), .count = static_cast<std::uint32_t>(list->index_count)};
            submit_index_list(list->layout.get(), &index_list, nullptr, 0);
            submitted = true;
        }
    }
    if (submitted) {
        finish_object_render();
    }
}
}
