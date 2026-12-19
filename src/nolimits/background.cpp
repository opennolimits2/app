#include "nolimits/background.hpp"

#include "engine/engine.hpp"
#include "engine/game_object.hpp"
#include "engine/render_moving_object.hpp"
#include "engine/scalar_math.hpp"
#include "engine/scene_query.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/view_state.hpp"
#include "nolimits/background_generator.hpp"
#include "nolimits/park_destruction.hpp"
#include "nolimits/sky_render.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/weather.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace nolimits {
namespace {
constexpr auto PI = 3.141592653589793;
constexpr auto TWO_PI = 6.283185307179586;
constexpr auto QUARTER_PI = 0.7853981633974483;
constexpr auto THREE_QUARTER_PI = 2.356194490192345;
constexpr auto FIVE_QUARTER_PI = 3.9269908169872414;
constexpr auto SEVEN_QUARTER_PI = 5.497787143782138;
constexpr auto HALF_PI = 1.5707963267948966;
constexpr auto THREE_HALF_PI = 4.71238898038469;
}

Background::Background(engine::RefObject* new_source_object)
    : source_object(engine::IntrusivePointer<engine::RefObject>::retained(new_source_object)) {
    collect_entries(static_cast<engine::GameObject*>(new_source_object));
    entries.shrink_to_fit();
}

void Background::collect_entries(engine::GameObject* object) {
    if (auto* const collision = object->collision_geometry.get(); collision != nullptr) {
        auto& entry = entries.emplace_back();
        entry.object = engine::IntrusivePointer<engine::RefObject>::retained(object);
        collision->compute_bounding_box(&entry.bounds, nullptr);
    }
    if (has_flag(object->flags, engine::GameObjectFlag::visible_children)) {
        return;
    }
    for (auto* child = object->first_child.get(); child != nullptr; child = child->next_sibling.get()) {
        collect_entries(child);
    }
}

bool Background::trace(std::int32_t mask, engine::Ray const* ray) const {
    for (auto const& entry : entries) {
        auto const mode = engine::SceneQueryMode::skip_non_solid | engine::SceneQueryMode::alpha_test_non_solid;
        if (static_cast<engine::GameObject*>(entry.object.get())->intersects_ray(mask, &mode, ray)) {
            return true;
        }
    }
    return false;
}

float background_blend_factor(float half_size, float radius, float x, float z) {
    auto const angle = std::atan2(x, -z);
    auto const wrapped = static_cast<double>(angle);
    auto heading = angle < 0 ? wrapped + TWO_PI : wrapped;
    double boundary_x = 0;
    double boundary_z = 0;
    if (heading > QUARTER_PI && heading <= THREE_QUARTER_PI) {
        boundary_x = static_cast<double>(half_size);
        boundary_z = std::tan(heading - HALF_PI) * boundary_x;
    } else if (heading > THREE_QUARTER_PI && heading <= FIVE_QUARTER_PI) {
        boundary_z = static_cast<double>(half_size);
        boundary_x = std::tan(heading - PI) * -boundary_z;
    } else if (heading > FIVE_QUARTER_PI && heading <= SEVEN_QUARTER_PI) {
        boundary_x = static_cast<double>(-half_size);
        boundary_z = std::tan(heading - THREE_HALF_PI) * boundary_x;
    } else {
        heading = heading > PI ? heading - TWO_PI : heading;
        boundary_z = static_cast<double>(-half_size);
        boundary_x = std::tan(heading) * -boundary_z;
    }
    auto const sine = std::sin(heading);
    auto const cosine = std::cos(heading);
    auto const scaled_radius = static_cast<double>(radius);
    auto const circle_x = sine * scaled_radius;
    auto const circle_z = scaled_radius * -cosine;
    auto const circle_offset_x = circle_x - boundary_x;
    auto const circle_offset_z = circle_z - boundary_z;
    auto const circle_squared_x = circle_offset_x * circle_offset_x;
    auto const circle_squared_z = circle_offset_z * circle_offset_z;
    auto const circle_distance = std::sqrt(circle_squared_x + circle_squared_z);
    auto const point_offset_x = static_cast<double>(x) - boundary_x;
    auto const point_offset_z = static_cast<double>(z) - boundary_z;
    auto const point_squared_x = point_offset_x * point_offset_x;
    auto const point_squared_z = point_offset_z * point_offset_z;
    auto const point_distance = std::sqrt(point_squared_z + point_squared_x);
    return static_cast<float>(point_distance / circle_distance);
}

namespace {
constexpr auto TERRAIN_BLEND_DISTANCE = 800.0f;
constexpr auto LOWEST_SHORE_HEIGHT = -2.0f;
}

float BackgroundGenerator::terrain_edge_height(float x, float blend, float z) const {
    auto const* const ground = terrain;
    if (ground == nullptr) {
        return ground_heights[0];
    }
    auto const half_x = ground->extent_x * 0.5;
    auto const half_z = ground->extent_z * 0.5;
    auto const position_x = static_cast<double>(x);
    auto const negative_half_x = -half_x;
    auto const below_edge_x = static_cast<float>(half_x + position_x);
    auto const inside_low_x = !(position_x < negative_half_x) ? 0.0f : below_edge_x;
    auto const above_edge_x = static_cast<float>(position_x - half_x);
    auto const outside_x = !(half_x < position_x) ? inside_low_x : above_edge_x;
    auto const position_z = static_cast<double>(z);
    auto outside_z = 0.0f;
    if (half_z < position_z) {
        outside_z = static_cast<float>(position_z - half_z);
    } else if (position_z < -half_z) {
        outside_z = static_cast<float>(half_z + position_z);
    }
    auto const squared_x = outside_x * outside_x;
    auto const squared_z = outside_z * outside_z;
    auto const distance = std::sqrt(squared_x + squared_z);
    auto const angle = std::atan2(x, -z);
    auto const wrapped = static_cast<double>(angle);
    auto const heading = angle < 0 ? wrapped + TWO_PI : wrapped;
    auto edge_x = 0.0;
    auto edge_z = 0.0f;
    if (heading >= QUARTER_PI && heading < THREE_QUARTER_PI) {
        edge_x = half_x;
        edge_z = static_cast<float>(half_x * std::tan(heading + -HALF_PI));
    } else if (heading >= THREE_QUARTER_PI && heading < FIVE_QUARTER_PI) {
        edge_z = static_cast<float>(half_z);
        edge_x = std::tan(heading + -PI) * -half_z;
    } else if (heading >= FIVE_QUARTER_PI && heading < SEVEN_QUARTER_PI) {
        edge_z = static_cast<float>(std::tan(heading + -THREE_HALF_PI) * negative_half_x);
        edge_x = negative_half_x;
    } else {
        edge_z = -static_cast<float>(half_z);
        edge_x = half_z * std::tan(heading);
    }
    auto const height = ground_heights[0] * (1 - blend) + ground_heights[1] * blend;
    if (!(distance < TERRAIN_BLEND_DISTANCE)) {
        return height;
    }
    engine::Vector3<float> edge = {.x = static_cast<float>(edge_x), .y = 0, .z = edge_z};
    engine::Vector3<float> normal;
    ground->height_and_normal_at(edge, normal, false);
    auto edge_height = edge.y;
    if (edge_height > LOWEST_SHORE_HEIGHT && edge_height < 0) {
        edge_height = LOWEST_SHORE_HEIGHT;
    }
    auto const smooth = smooth_step(distance / TERRAIN_BLEND_DISTANCE);
    return edge_height * (1 - smooth) + smooth * height;
}

void Background::render(engine::ViewState* view_state) {
    for (auto& entry : entries) {
        auto plane_mask = view_state->active_plane_mask;
        if (view_state->intersects_oriented_box(entry.bounds, plane_mask)) {
            static_cast<engine::GameObject*>(entry.object.get())->render_tree(view_state, false);
        }
    }
}
}
