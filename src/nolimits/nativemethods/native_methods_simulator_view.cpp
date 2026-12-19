#include "engine/linear_algebra.hpp"
#include "nolimits/nativemethods/native_methods.hpp"
#include "engine/entity.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/lua/engine_access.hpp"
#include "nolimits/script_generic_owner_container.hpp"
#include "nolimits/external_ride_camera.hpp"
#include "nolimits/main.hpp"
#include "nolimits/park.hpp"
#include "nolimits/play_views.hpp"
#include "nolimits/play.hpp"
#include "nolimits/script_camera.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/track_position.hpp"

#include <cmath>
#include <cstdint>
#include <cstring>

namespace nolimits::nativemethods::com::nolimitscoaster {
namespace {
constexpr std::int32_t VECTOR_COMPONENT_COUNT = 3;
constexpr std::int32_t NO_TRACK_INDEX = -1;
}

void simulator_get_field_of_view_x_angle(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    state->native_discard_reference();
    float angle = 0;
    if (auto const* views = play_views_instance(); views != nullptr) {
        auto const& tangents = views->perspective_view.view_state.secondary_tangents;
        auto const right = std::atan(tangents.y);
        angle = right + std::atan(tangents.x);
    }
    state->native_push_float(angle);
    state->native_method = nullptr;
}

void simulator_get_field_of_view_y_angle(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    state->native_discard_reference();
    float angle = 0;
    if (auto const* views = play_views_instance(); views != nullptr) {
        auto const& tangents = views->perspective_view.view_state.secondary_tangents;
        auto const top = std::atan(tangents.w);
        angle = top + std::atan(tangents.z);
    }
    state->native_push_float(angle);
    state->native_method = nullptr;
}

void simulator_get_view_position(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Simulator>();
    auto const handle = state->native_pop_reference();
    state->native_discard_reference();
    if (handle != 0) {
        engine::Vector3<float> position;
        if (auto const* views = play_views_instance(); views != nullptr) {
            position = views->camera_setup.head_position;
        }
        state->set_object_field(handle, native.vector3f_fields.x.word, position);
    }
    state->native_method = nullptr;
}

void simulator_get_view_matrix(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Simulator>();
    auto const handle = state->native_pop_reference();
    state->native_discard_reference();
    if (handle != 0) {
        auto const elements = state->object_words(handle)[native.matrix_fields.elements.word];
        auto* const words = state->checked_object_words(elements) + engine::nlvm::array_elements_word;
        engine::Matrix4x4<float> matrix = {};
        if (auto const* views = play_views_instance(); views != nullptr) {
            engine::convert_to_matrix4x4<float, float>(views->camera_setup.head_camera, matrix);
        }
        engine::nlvm::store_value(words, matrix);
    }
    state->native_method = nullptr;
}

void simulator_get_terrain_height_and_normal_approx(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Simulator>();
    auto const normal_handle = state->native_pop_reference();
    auto const z = state->native_pop_float();
    auto const x = state->native_pop_float();
    state->native_discard_reference();
    float height = 0;
    if (auto const* play = Play::instance(); play != nullptr) {
        if (auto const* terrain = play->park->terrain.get(); terrain != nullptr) {
            engine::Vector3<float> normal;
            height = terrain->height_at(x, z, normal_handle == 0 ? nullptr : &normal);
            if (normal_handle != 0) {
                state->native_set_float_fields(normal_handle, VECTOR_COMPONENT_COUNT, &native.vector3f_fields.x, &normal.x);
            }
        }
    }
    state->native_push_float(height);
    state->native_method = nullptr;
}

void simulator_get_terrain_height_and_normal(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Simulator>();
    auto const normal_handle = state->native_pop_reference();
    auto const smooth_normal = state->native_pop_int();
    engine::Vector3<float> point;
    point.z = state->native_pop_float();
    point.y = 0;
    point.x = state->native_pop_float();
    state->native_discard_reference();
    float height = 0;
    if (auto const* play = Play::instance(); play != nullptr) {
        if (auto const* terrain = play->park->terrain.get(); terrain != nullptr) {
            engine::Vector3<float> normal;
            terrain->height_and_normal_at(point, normal, smooth_normal != 0);
            if (normal_handle != 0) {
                state->native_set_float_fields(normal_handle, VECTOR_COMPONENT_COUNT, &native.vector3f_fields.x, &normal.x);
            }
            height = point.y;
        }
    }
    state->native_push_float(height);
    state->native_method = nullptr;
}

void simulator_intern_find_nearest_coaster_track(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Simulator>();
    auto const track_pos = state->native_pop_reference();
    auto const maximum_distance = state->native_pop_float();
    auto const position = state->native_pop_reference();
    state->native_discard_reference();
    std::int32_t found = 0;
    if (auto const* play = Play::instance(); play != nullptr && position != 0 && track_pos != 0) {
        NLTrackPos nearest;
        auto const point = state->object_field<engine::Vector3<float>>(position, native.vector3f_fields.x.word);
        auto const coaster = play->park->find_nearest_coaster(&point, maximum_distance, false, 1, true, &nearest);
        if (auto const* nearest_coaster = static_cast<NLCoaster const*>(coaster.get()); nearest_coaster != nullptr) {
            auto const track_index = nearest_coaster->find_track_index(&nearest.track);
            if (track_index != NO_TRACK_INDEX) {
                state->native_set_int_field(track_pos, &native.track_pos_coaster, nearest_coaster->entity_id);
                state->native_set_double_field(track_pos, &native.track_pos_position, nearest.step_coord.value);
                state->native_set_int_field(track_pos, &native.track_pos_track_index, track_index);
            }
            found = track_index != NO_TRACK_INDEX ? 1 : 0;
        }
    }
    state->native_push_int(found);
    state->native_method = nullptr;
}

void simulator_is_viewer_inside_sphere(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<Simulator>();
    auto const radius = state->native_pop_float();
    auto const position = state->native_pop_reference();
    state->native_discard_reference();
    auto const* views = play_views_instance();
    std::int32_t inside = 0;
    if (radius > 0.0f && position != 0 && views != nullptr) {
        auto const point = state->object_field<engine::Vector3<float>>(position, native.vector3f_fields.x.word);
        auto const delta_x = views->camera_setup.head_position.x - point.x;
        auto const delta_y = views->camera_setup.head_position.y - point.y;
        auto const delta_z = views->camera_setup.head_position.z - point.z;
        auto const squared_y = delta_y * delta_y;
        auto distance_squared = delta_x * delta_x + squared_y;
        distance_squared = delta_z * delta_z + distance_squared;
        auto const squared_radius = radius * radius;
        inside = distance_squared <= squared_radius ? 1 : 0;
    }
    state->native_push_int(inside);
    state->native_method = nullptr;
}

void simulator_intern_create_external_ride_view(VMState* state) {
    auto const owner = static_cast<std::uint32_t>(state->native_pop_reference());
    state->native_discard_reference();
    std::int32_t entity = 0;
    if (Play::instance() != nullptr && owner != 0) {
        engine::IntrusivePointer<ScriptGenericOwnerContainer> container;
        ScriptGenericOwnerContainer::acquire(container, state, owner);
        engine::IntrusivePointer<ExternalRideCamera> const camera(lua::create_external_ride_camera());
        entity = camera->entity_id;
        container->add(camera.get());
    }
    state->native_push_int(entity);
}
}
