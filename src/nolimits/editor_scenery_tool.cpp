#include "nolimits/editor_tool_input.hpp"

#include "engine/job_progress_step.hpp"
#include "engine/ray.hpp"
#include "engine/ray_intersection.hpp"
#include "engine/vector.hpp"
#include "nolimits/edit_view.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/editor_pick_position.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_bounds.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/settings.hpp"

#include <cmath>
#include <cstdint>
#include <limits>

namespace nolimits {
namespace {
constexpr std::uint32_t SURFACE_LAYER_MASK = 0x13005;
constexpr std::int32_t job_message_level = 0xa;
}

bool Editor::pick_scenery_surface(EditView* edit_view, engine::gui::Point const* point, std::int32_t action, std::uint8_t const*,
                                    engine::Vector3<float>* position, engine::Vector3<float>* rotation) {
    if (action == 0) {
        return false;
    }
    if (!confirm_view_display(edit_view, EditViewLayer::scenery, false)) {
        return false;
    }
    engine::Vector3<float> origin;
    engine::Vector3<float> direction;
    if (!edit_view->pick_ray(static_cast<float>(point->x), static_cast<float>(point->y), origin, direction)) {
        return false;
    }
    engine::RayIntersection ray(std::numeric_limits<float>::max());
    ray.layer_mask = edit_view->shortcut_mask & SURFACE_LAYER_MASK;
    ray.trace_flags = engine::SceneQueryMode::skip_non_solid;
    engine::Ray const cursor_ray = {.origin = origin, .direction = direction};
    if (!engine::intersect_scene(&ray, &cursor_ray)) {
        return false;
    }
    engine::Vector3<float> hit = ray.hit_position;
    clamp_to_park_bounds(hit);
    auto const difference_x = hit.x - origin.x;
    auto const difference_y = hit.y - origin.y;
    auto const difference_z = hit.z - origin.z;
    auto squared = difference_y * difference_y;
    squared = difference_x * difference_x + squared;
    squared = difference_z * difference_z + squared;
    auto const distance = std::sqrt(squared);
    auto const close = distance < 0x1p-22f;
    auto const in_reach = distance < 250.0f;
    if (!(close || in_reach)) {
        return false;
    }
    auto const normal = ray.hit_plane.normal;
    *position = hit;
    rotation->y = 0.0f;
    rotation->z = 0.0f;
    auto const normal_x_squared = normal.x * normal.x;
    auto const normal_z_squared = normal.z * normal.z;
    auto const planar_length = std::sqrt(normal_z_squared + normal_x_squared);
    rotation->x = std::atan2(planar_length, normal.y);
    if (std::fabs(normal.y) < 0.999f) {
        rotation->y = std::atan2(normal.x, normal.z);
    }
    return true;
}

bool Editor::pick_scenery_terrain_position(EditView* edit_view, engine::gui::Point const* point, std::int32_t action, std::uint8_t const*,
                                             engine::Vector3<float>* position, float* distance) {
    if (action == 0) {
        return false;
    }
    if (!confirm_view_display(edit_view, EditViewLayer::scenery, false)) {
        return false;
    }
    auto const mode = PickPositionMode::terrain_tile | PickPositionMode::closest_object | PickPositionMode::snap;
    auto const pick = pick_editor_position(park.get(), edit_view, &mode, &pick_hint, static_cast<float>(point->x), static_cast<float>(point->y),
                                           1.0f);
    if (pick.hit == 0) {
        return false;
    }
    remember_picked_position(pick.position, position);
    *distance = pick.distance;
    return true;
}

bool Editor::pick_scenery_position(EditView* edit_view, engine::gui::Point const* point, std::int32_t action, std::uint8_t const*,
                                     engine::Vector3<float>* position) {
    if (action == 0) {
        return false;
    }
    if (!confirm_view_display(edit_view, EditViewLayer::scenery, false)) {
        return false;
    }
    auto const mode = PickPositionMode::closest_object | PickPositionMode::snap;
    auto const pick = pick_editor_position(park.get(), edit_view, &mode, &pick_hint, static_cast<float>(point->x), static_cast<float>(point->y),
                                           0.25f);
    if (pick.hit == 0) {
        return false;
    }
    remember_picked_position(pick.position, position);
    return true;
}

void Editor::add_scenery_tool_button(EditView* edit_view, engine::gui::Point const* point, std::int32_t action, std::uint8_t const*) {
    if (action == 0) {
        return;
    }
    if (park == nullptr) {
        return;
    }
    if (scenery_path.text.empty()) {
        return;
    }
    if (!confirm_view_display(edit_view, EditViewLayer::scenery, false)) {
        return;
    }
    engine::JobState job;
    std::int32_t result = 0;
    auto scene_object = park->load_scene_object(job, scenery_path, 0, nullptr, &result);
    place_scene_object(edit_view, point, job, scene_object);
    engine::show_job_messages(&job, job_message_level);
}
}
