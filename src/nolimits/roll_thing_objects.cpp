#include "nolimits/roll_thing_objects.hpp"

#include "engine/game_object.hpp"
#include "engine/graph_tools.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/moving_mesh_object.hpp"
#include "engine/moving_object.hpp"
#include "engine/node.hpp"
#include "engine/node_cache.hpp"
#include "engine/node_owner.hpp"
#include "engine/node_runtime_cache_node.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "engine/quaternion.hpp"
#include "engine/scalar_math.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/string_tools.hpp"
#include "engine/texture.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/train.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

namespace nolimits {

namespace {
constexpr double QUARTER_TURN = engine::radians(90.0);

struct PendingWheel {
    engine::IntrusivePointer<engine::GameObject> object;
    std::string name;
    float rate = 0;
    float phase = 0;
    float rotation_scale = 1;
    bool flip_rotation = false;
};

void remove_translation(engine::Matrix4x3rm<float>& matrix) {
    matrix.rows[0][3] = 0;
    matrix.rows[1][3] = 0;
    matrix.rows[2][3] = 0;
}

}

bool collect_wheel_animation(std::vector<WheelAnimation>* wheels, engine::GameObject* object) {
    PendingWheel pending;
    if (object == nullptr) {
        return false;
    }
    auto* const mesh_object = dynamic_cast<engine::MovingMeshObject*>(object);
    if (mesh_object == nullptr) {
        return false;
    }
    auto const mesh_node = mesh_object->mesh_node;
    if (mesh_node == nullptr) {
        return false;
    }
    auto* const node_owner = mesh_node->owner.get();
    if (node_owner == nullptr) {
        return false;
    }
    auto* const mesh_source = node_owner->mesh.get();
    if (mesh_source == nullptr) {
        return false;
    }
    auto const flip_slot = engine::slot_of_name("nolimits_flipwheelrotation");
    auto const scale_slot = engine::slot_of_name("nolimits_scalewheelrotation");
    for (engine::GameObject const* ancestor = object; ancestor != nullptr; ancestor = ancestor->parent_object) {
        std::array<std::uint32_t, 4> integers;
        if (ancestor->slot_integers(flip_slot, integers)) {
            pending.flip_rotation = integers[0] != 0;
        }
        std::array<float, 4> floats;
        if (ancestor->slot_floats(scale_slot, floats)) {
            pending.rotation_scale = floats[0];
        }
    }
    for (engine::Node const* node = mesh_node.get(); node != nullptr; node = node->parent.get()) {
        if (static_cast<std::int32_t>(node->rotation_keys.size()) < 2) {
            continue;
        }
        if (!engine::starts_with(node->name.c_str(), "WHEEL") && !engine::starts_with(node->name.c_str(), "AWHEEL") &&
            !engine::starts_with(node->name.c_str(), "BWHEEL")) {
            continue;
        }
        pending.phase = static_cast<float>(engine::random_fraction());
        pending.name = node->name;
        if (engine::starts_with(node->name.c_str(), "AWHEEL") || engine::starts_with(node->name.c_str(), "BWHEEL")) {
            for (auto const& wheel : *wheels) {
                if (std::strcmp(wheel.name.c_str() + 1, pending.name.c_str() + 1) == 0) {
                    pending.phase = wheel.phase;
                    break;
                }
            }
        }
        if (pending.object.get() != object) {
            pending.object = engine::IntrusivePointer<engine::GameObject>::retained(object);
        }
        pending.rate = 0;
        auto const& keys = node->rotation_keys;
        engine::NodeCache cache;
        auto reference = cache.acquire(mesh_node.get());
        reference->update(keys[0].time);
        auto const& local_frame = static_cast<engine::MovingObject*>(object)->local_frame;
        auto const first_world = reference->world;
        auto const first_pose = local_frame * first_world;
        auto const angle_magnitude = static_cast<double>(std::fabs(keys[1].key.angle));
        auto update_time = keys[1].time;
        if (angle_magnitude >= QUARTER_TURN) {
            update_time = update_time * (QUARTER_TURN / angle_magnitude);
        }
        reference->update(update_time);
        auto const second_world = reference->world;
        auto second_pose = local_frame * second_world;
        remove_translation(second_pose);
        auto first_rotation = first_pose;
        remove_translation(first_rotation);
        auto const inverse_source = first_rotation;
        inverse_source.invert_affine_into(first_rotation);
        auto const relative = second_pose * first_rotation;
        engine::Quaternion<float> rotation;
        rotation.set_from_matrix(relative);
        engine::Vector3<float> axis;
        float angle;
        rotation.to_axis_angle(axis, angle);
        auto const squared_yz = axis.y * axis.y;
        auto const squared_xyz_partial = axis.x * axis.x + squared_yz;
        auto const squared_length = axis.z * axis.z + squared_xyz_partial;
        auto const axis_length = std::sqrt(squared_length);
        if (axis_length < 0x1p-22f) {
            axis.x = 0;
            axis.y = 0;
            axis.z = 0;
        } else {
            auto const inverse_length = 1.0f / axis_length;
            axis.x = axis.x * inverse_length;
            axis.y = axis.y * inverse_length;
            axis.z = axis.z * inverse_length;
        }
        auto const vertex_count = mesh_source->get_vertex_count();
        if (vertex_count >= 2) {
            auto const count = static_cast<std::uint32_t>(vertex_count);
            std::vector<engine::Vector3<double>> samples(count);
            for (std::uint64_t index = 0; index != count; ++index) {
                engine::Vector3<float> position;
                mesh_source->get_vertex_position(static_cast<std::int32_t>(index), &position);
                engine::Vector3<float> transformed;
                engine::transform_point_matrix4x3rm_dispatched(first_pose, position, transformed);
                auto const component = engine::GraphTools::perpendicular_component(transformed, axis, true);
                samples[index] = {
                    .x = static_cast<double>(component.x), .y = static_cast<double>(component.y), .z = static_cast<double>(component.z)};
            }
            double sum_x = 0;
            double sum_y = 0;
            double sum_z = 0;
            for (std::uint32_t index = 0; index != count; ++index) {
                sum_x = sum_x + samples[index].x;
                sum_y = sum_y + samples[index].y;
                sum_z = sum_z + samples[index].z;
            }
            auto const divisor = static_cast<double>(vertex_count);
            auto const mean_x = sum_x / divisor;
            auto const mean_y = sum_y / divisor;
            auto const mean_z = sum_z / divisor;
            double maximum_squared_distance = 0;
            for (std::uint32_t index = 0; index != count; ++index) {
                auto const offset_x = samples[index].x - mean_x;
                auto const offset_y = samples[index].y - mean_y;
                auto const offset_z = samples[index].z - mean_z;
                auto const squared_y = offset_y * offset_y;
                auto const squared_xy = offset_x * offset_x + squared_y;
                auto const squared_distance = offset_z * offset_z + squared_xy;
                if (squared_distance > maximum_squared_distance) {
                    maximum_squared_distance = squared_distance;
                }
            }
            auto const radius = std::sqrt(maximum_squared_distance);
            if (radius > 0x1p-22) {
                pending.rate = static_cast<float>(1.0 / radius / 0x1.921fb6p+2);
            }
        }
        if (pending.flip_rotation) {
            pending.rate = -pending.rate;
        }
        if (pending.rotation_scale != 1.0f) {
            pending.rate = pending.rotation_scale * pending.rate;
        }
        set_animation_time(*object, static_cast<double>(pending.phase));
        wheels->push_back({.object = pending.object,
                           .name = pending.name,
                           .rate = pending.rate,
                           .phase = pending.phase,
                           .rotation_scale = pending.rotation_scale,
                           .flip_rotation = pending.flip_rotation});
        return true;
    }
    return false;
}

}
