#include "nolimits/editor_pick_region.hpp"

#include "engine/game_object.hpp"
#include "engine/ray.hpp"
#include "engine/ray_intersection.hpp"
#include "nolimits/edit_object_pick_object_message.hpp"
#include "nolimits/edit_view.hpp"
#include "nolimits/track_point.hpp"

#include <cfloat>
#include <cstdint>
#include <utility>

namespace nolimits {

engine::IntrusivePointer<PickObject> pick_object_under_cursor(EditView* edit_view, engine::gui::Point const* point, std::int64_t* index, double* distance,
                                                          engine::Vector3<float>* position) {
    engine::IntrusivePointer<PickObject> result;
    engine::Vector3<float> origin;
    engine::Vector3<float> direction;
    if (!edit_view->pick_ray(static_cast<float>(point->x), static_cast<float>(point->y), origin, direction)) {
        return result;
    }
    auto const pickable_layers = edit_view->shortcut_mask & ~static_cast<std::uint32_t>(EditViewLayer::spline_views);
    engine::RayIntersection intersection(FLT_MAX);
    intersection.distance = 2660.43f;
    intersection.layer_mask = pickable_layers;
    intersection.variant_mask = edit_view->variant_mask;
    PickObject* scene_pick = nullptr;
    float scene_distance_squared = 0.0f;
    engine::Ray const cursor_ray = {.origin = origin, .direction = direction};
    if (engine::intersect_scene(&intersection, &cursor_ray)) {
        auto const* const top = intersection.topmost_object();
        if (top != nullptr) {
            EditObjectPickObjectMessage message;
            if (const_cast<engine::GameObject*>(top)->handle_message(&message)) {
                scene_pick = static_cast<PickObject*>(message.pick_object);
                if (scene_pick != nullptr) {
                    result = engine::IntrusivePointer<PickObject>::retained(scene_pick);
                    auto const x_offset = origin.x - intersection.hit_position.x;
                    auto const y_offset = origin.y - intersection.hit_position.y;
                    auto const z_offset = origin.z - intersection.hit_position.z;
                    scene_distance_squared = x_offset * x_offset + y_offset * y_offset + z_offset * z_offset;
                    *index = -1;
                    *distance = 0.0;
                    *position = intersection.hit_position;
                }
            }
        }
    }
    engine::FrustumQuery region;
    bool object_found = false;
    auto const saved_layers = std::exchange(edit_view->shortcut_mask, pickable_layers);
    auto const region_found = edit_view->query_pick_region(&region, point, &object_found);
    edit_view->shortcut_mask = saved_layers;
    if (region_found && region.object != nullptr) {
        auto* const candidate = static_cast<PickObject*>(
            const_cast<void*>(region.object->query_interface(track_point_interface_identifier())));
        if (candidate != nullptr) {
            auto const x_offset = origin.x - region.position.x;
            auto const y_offset = origin.y - region.position.y;
            auto const z_offset = origin.z - region.position.z;
            auto const region_distance_squared = x_offset * x_offset + y_offset * y_offset + z_offset * z_offset;
            if (scene_pick == nullptr || region_distance_squared < scene_distance_squared || object_found) {
                if (scene_pick != candidate) {
                    result = engine::IntrusivePointer<PickObject>::retained(candidate);
                }
                *index = region.index;
                *distance = region.distance;
                *position = region.position;
            }
        }
    }
    return result;
}
}
