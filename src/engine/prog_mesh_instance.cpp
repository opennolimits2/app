#include "engine/prog_mesh_instance.hpp"

#include "engine/allege.hpp"
#include "engine/entity.hpp"
#include "engine/frame_statistics.hpp"
#include "engine/model.hpp"
#include "engine/moving_camera_object.hpp"
#include "engine/prog_mesh_index_list.hpp"
#include "engine/prog_mesh_node_object.hpp"
#include "engine/prog_mesh_object.hpp"
#include "engine/render_object.hpp"
#include "engine/scalar_math.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine {
namespace {

ProgMeshGroup* group_of_mesh(ProgMeshObject const& mesh, RefObject* key) {
    for (auto const& group : mesh.groups) {
        if (group->mesh == key) {
            return group.get();
        }
    }
    return nullptr;
}
}

ProgMeshInstance::~ProgMeshInstance() = default;

std::unique_ptr<ProgMeshIndexBuffer> const* ProgMeshInstance::select_discrete_render_list(ViewState const* view) {
    auto const frame = render_view_counter();
    if (frame == level_of_detail_frame) {
        return render_list;
    }
    level_of_detail_frame = frame;
    auto* const object = prog_mesh.get();
    auto const count = object->discrete_render_list_count;
    ASSERT(count >= 1);
    std::int32_t upper = 1;
    if (count != 1) {
        auto const distance = view->level_of_detail_distance(bounding_box.center);
        upper = count;
        for (std::int32_t index = 1; index != count; ++index) {
            if (object->render_list_distances[static_cast<std::size_t>(index)] > distance) {
                upper = index;
                break;
            }
        }
    }
    auto const list_index = upper > 1 ? upper : 1;
    ASSERT(list_index <= count);
    render_list = object->render_lists[static_cast<std::size_t>(list_index - 1)].data();
    return render_list;
}

std::unique_ptr<ProgMeshIndexList> const* ProgMeshInstance::select_continuous_render_list(ViewState const* view) {
    auto* const object = prog_mesh.get();
    auto const frame = render_view_counter();
    std::int32_t current_level;
    if (frame == level_of_detail_frame) {
        current_level = level;
    } else {
        level_of_detail_frame = frame;
        current_level = object->level_at(*view, bounding_box.center);
        level = current_level;
    }
    auto const selected = object->nearest_index_list(current_level);
    auto const previous_level = object->index_counts[static_cast<std::size_t>(selected)];
    ++progressive_mesh_level_selection_count;
    if (current_level != previous_level) {
        progressive_mesh_level_change_total() +=static_cast<std::uint32_t>(wrapped_absolute(
            static_cast<std::int32_t>(static_cast<std::uint32_t>(current_level) - static_cast<std::uint32_t>(previous_level))));
        object->index_counts[static_cast<std::size_t>(selected)] = current_level;
        if (current_level > previous_level) {
            object->advance_index_list_level(selected, previous_level, current_level);
        } else {
            object->retreat_index_list_level(selected, previous_level, current_level);
        }
    }
    return object->index_lists[static_cast<std::size_t>(selected)].data();
}

ProgMeshInstance::ProgMeshInstance(ProgMeshObject* mesh, Model* model, GameObjectFlag const* construction_flags)
    : MovingObject(construction_flags, model, nullptr), prog_mesh(IntrusivePointer<ProgMeshObject>::retained(mesh)) {
    render_list = nullptr;
    level_of_detail_frame = -1;
    discrete_levels = mesh->discrete_levels;
    level = mesh->level;
    auto const node_count = static_cast<std::int32_t>(model->node_count());
    for (std::int32_t node_index = 0; node_index < node_count; ++node_index) {
        auto* const node = model->node_at(node_index);
        auto* const owner = node->owner.get();
        if (owner == nullptr) {
            continue;
        }
        auto* const group = group_of_mesh(*mesh, owner->mesh.get());
        if (group == nullptr) {
            continue;
        }
        auto const node_flags = *construction_flags | GameObjectFlag::child_object;
        IntrusivePointer<ProgMeshNodeObject> const created(new ProgMeshNodeObject(node, this, &node_flags, this));
        auto& indices = created->sub_object_indices;
        indices.reserve(group->sub_objects.size());
        for (std::size_t position = 0; position != group->sub_objects.size(); ++position) {
            indices.push_back(mesh->index_of_sub_object(group->sub_objects[position]));
        }
        add_child(created.get());
    }
    auto const camera_node_count = static_cast<std::int32_t>(model->node_count());
    for (std::int32_t node_index = 0; node_index < camera_node_count; ++node_index) {
        auto* const node = model->node_at(node_index);
        if (node->camera_transform == nullptr) {
            continue;
        }
        auto const camera_flags = *construction_flags | GameObjectFlag::child_object;
        IntrusivePointer<MovingCameraObject> const camera(new MovingCameraObject(&camera_flags, nullptr, this));
        camera->set_node(node);
        add_child(camera.get());
    }
    ASSERT(prog_mesh->discrete_render_list_count > 0);
    render_list = mesh->render_lists[0].data();
    shrink_to_fit();
}
}
