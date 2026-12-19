#include "engine/render_moving_object.hpp"

#include "engine/game_object.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/moving_camera_object.hpp"
#include "engine/moving_mesh_object.hpp"
#include "engine/program_environment.hpp"
#include "engine/ref_object.hpp"
#include "engine/render_moving_object_node.hpp"
#include "engine/render_object.hpp"

#include <cstdint>
#include <vector>

namespace engine {
namespace {
struct NodeList {
    std::vector<Node*> nodes;
};
}

RenderMovingObject::RenderMovingObject(JobState& job, ShaderFlag const* shader_flags, GameObjectFlag const* object_flags, Model* model)
    : MovingMeshObject(object_flags, model, nullptr) {
    auto const shader_flags_copy = *shader_flags;
    auto const flags_copy = *object_flags;
    data.reset(new RenderMovingObjectData(job, &shader_flags_copy, &flags_copy, model));
    build_nodes();
}

RenderMovingObject::RenderMovingObject(RenderMovingObjectData* source)
    : MovingMeshObject(&source->flags, source->model.get(), nullptr),
      data(IntrusivePointer<RenderMovingObjectData>::retained(source)) {
    build_nodes();
}

IntrusivePointer<RefObject> RenderMovingObject::clone() const {
    auto* const created = new RenderMovingObject(data.get());
    IntrusivePointer<RefObject> result(created);
    set_distance_fade(created, false, minimum_visible_distance, maximum_visible_distance);
    return result;
}

RenderMovingObject::~RenderMovingObject() = default;

void RenderMovingObject::build_nodes() {
    NodeList mesh_nodes;
    auto* const model = data->model.get();
    bool has_camera = false;
    for (auto const& model_node : model->nodes) {
        bool const is_camera = model_node->camera_transform != nullptr;
        if (model_node->owner != nullptr) {
            mesh_nodes.nodes.emplace_back(model_node.get());
        }
        has_camera = has_camera || is_camera;
    }
    auto const needs_child_objects = mesh_nodes.nodes.size() != 1 || has_camera;
    if (needs_child_objects) {
        if (!mesh_nodes.nodes.empty() && !data->entries.empty()) {
            for (auto* const model_node : mesh_nodes.nodes) {
                auto* const current_data = data.get();
                if (current_data->entries.empty()) {
                    continue;
                }
                auto* const key = model_node->owner->mesh.get();
                auto const* const entry = current_data->find_entry(key);
                if (entry == nullptr) {
                    continue;
                }
                auto* const render_object = entry->render_object.get();
                if (render_object == nullptr) {
                    continue;
                }
                auto* const box_cache = current_data->acquire_box_cache(static_cast<MeshBase*>(key));
                auto const node_flags = data->flags | GameObjectFlag::child_object;
                IntrusivePointer<RenderMovingObjectNode> const created(
                    new RenderMovingObjectNode(render_object, model_node, box_cache, &node_flags, model, this));
                add_child(created.get());
            }
        }
    } else if (!data->entries.empty()) {
        auto* const model_node = mesh_nodes.nodes[0];
        auto* const owner = model_node->owner.get();
        auto* const key = owner->mesh.get();
        auto const* const entry = data->find_entry(key);
        auto* const render_object = entry != nullptr ? entry->render_object.get() : nullptr;
        if (render_object != nullptr) {
            if (level_of_detail_source.get() != render_object) {
                level_of_detail_source = IntrusivePointer<RenderObject const>::retained(render_object);
            }
            set_affected_by_lights(!has_flag(render_object->flags, GameObjectFlag::unaffected_by_lights));
            set_uses_light_state_bits(has_flag(render_object->flags, GameObjectFlag::receives_light_state_bits));
            flags = (flags & ~GameObjectFlag::uses_blend) | (render_object->flags & GameObjectFlag::uses_blend);
            auto* const box_cache = data->acquire_box_cache(static_cast<MeshBase*>(key));
            set_node(model_node, box_cache);
            if (owner->hidden) {
                set_hidden(true);
            }
        }
    }
    if (has_camera) {
        for (auto const& model_node : model->nodes) {
            if (model_node->camera_transform == nullptr) {
                continue;
            }
            auto const camera_flags = data->flags | GameObjectFlag::child_object;
            IntrusivePointer<MovingCameraObject> const camera(new MovingCameraObject(&camera_flags, nullptr, this));
            camera->set_node(model_node.get());
            add_child(camera.get());
        }
    }
    update_hierarchy(true, false, 0);
    shrink_to_fit();
}

std::int32_t RenderMovingObject::select_level_of_detail(ViewState const& view) const {
    if (level_of_detail_source == nullptr) {
        return -1;
    }
    if (outside_visible_distance(view, *this)) {
        return -1;
    }
    return level_of_detail_source->select_level_of_detail_at(view, bounding_box.center);
}

void RenderMovingObject::render(ViewState const* view, std::int32_t level_of_detail) {
    level_of_detail_source->render_for_owner(view, level_of_detail, this);
}

bool RenderMovingObject::draw_debug_bounds(ViewState const* view, std::int32_t plane_mask, DebugDrawFlag const* mode, DynamicDraw* draw) {
    if (!has_flag(*mode, DebugDrawFlag::object_bounds) || data == nullptr) {
        return false;
    }
    if (outside_visible_distance(*view, *this)) {
        return false;
    }
    return GameObject::draw_debug_bounds(view, plane_mask, mode, draw);
}
}
