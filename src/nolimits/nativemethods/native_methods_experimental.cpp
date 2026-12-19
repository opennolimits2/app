#include "nolimits/nativemethods/native_methods.hpp"

#include "engine/linear_algebra.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/program_environment.hpp"
#include "engine/quaternion.hpp"
#include "engine/scalar_math.hpp"
#include "engine/spin_lock.hpp"
#include "engine/stereo_view_setup.hpp"
#include "nolimits/axis_angle.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/main.hpp"
#include "nolimits/play_views.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/telemetry_server.hpp"
#include "nolimits/train.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <string>

namespace nolimits::nativemethods::com::nolimitscoaster {
namespace {
constexpr std::uint32_t TELEMETRY_CUSTOM_VALUE_COUNT = 0x100;
using engine::nlvm::array_elements_word;
constexpr std::int32_t VECTOR_COMPONENT_COUNT = 3;

void set_matrix(VMState* state, std::uint32_t array, engine::Matrix4x4<float> const& matrix) {
    state->set_object_field(array, array_elements_word, matrix);
}

void set_identity(VMState* state, std::uint32_t array) {
    set_matrix(state, array, engine::Matrix4x4<float>::identity());
}

std::array<float, 4> controller_inputs(engine::HeadMountedPose const& pose) {
    return {pose.stick.x, pose.stick.y, pose.trigger, pose.reserved_axis};
}

void write_quaternion(VMState* state, std::uint32_t handle, Experimental const& native, engine::Quaternion<float> const& quaternion) {
    state->set_object_field(handle, native.vector4f_fields.x.word, quaternion);
}
}

void experimental_get_motion_simulator_pitch_roll(VMState* state, RuntimeMethod const* method) {
    static float motion_simulator_yaw = 0;
    state->native_method = method;
    auto const& native = *static_cast<Experimental const*>(method->native_data);
    auto const vector_handle = state->native_pop_reference();
    auto const matrix_handle = state->native_pop_reference();
    if (matrix_handle == 0) {
        state->throw_null_pointer_exception(state->instruction_pointer);
    }
    auto matrix = native.read_matrix(state, matrix_handle);
    std::array<std::int32_t, VECTOR_COMPONENT_COUNT> read_components;
    state->native_get_int_fields(vector_handle, VECTOR_COMPONENT_COUNT, &native.vector3f_fields.x, read_components.data());
    std::array<float, VECTOR_COMPONENT_COUNT> components = {0.0f, 0.0f, 0.0f};
    engine::Vector3<float> const forward = {0.0f, 0.0f, -1.0f};
    engine::Vector3<float> const up = {0.0f, 1.0f, 0.0f};
    engine::Vector3<float> rotated_forward;
    engine::rotate_vector_matrix4x4_dispatched(matrix, forward, rotated_forward);
    engine::Vector3<float> rotated_up;
    engine::rotate_vector_matrix4x4_dispatched(matrix, up, rotated_up);
    auto const forward_horizontal = std::sqrt(rotated_forward.x * rotated_forward.x + rotated_forward.z * rotated_forward.z);
    auto const forward_pitch = std::atan2(rotated_forward.y, forward_horizontal);
    if (std::fabs(forward_pitch) < engine::radians(80.0f)) {
        motion_simulator_yaw = std::atan2(-rotated_forward.x, -rotated_forward.z);
    }
    engine::Matrix4x4<float> yaw_rotation;
    yaw_rotation.set_rotation_around_y(-motion_simulator_yaw);
    engine::Vector3<float> yawed_forward;
    engine::rotate_vector_matrix4x4_dispatched(yaw_rotation, rotated_forward, yawed_forward);
    auto const length = std::sqrt(yawed_forward.x * yawed_forward.x + yawed_forward.y * yawed_forward.y + yawed_forward.z * yawed_forward.z);
    auto direction_x = 0.0f;
    auto direction_y = 0.0f;
    auto direction_z = 0.0f;
    if (!(length < 0x1p-22f)) {
        auto const inverse_length = 1.0f / length;
        direction_x = yawed_forward.x * inverse_length;
        direction_y = yawed_forward.y * inverse_length;
        direction_z = yawed_forward.z * inverse_length;
    }
    auto const direction_horizontal = std::sqrt(direction_x * direction_x + direction_z * direction_z);
    auto const pitch = std::atan2(direction_y, direction_horizontal);
    engine::Matrix4x4<float> orientation = {{{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}}}};
    orientation.rotate_locally_around_x(-pitch);
    orientation.rotate_locally_around_y(-motion_simulator_yaw);
    engine::Vector3<float> oriented_up;
    engine::rotate_vector_matrix4x4_dispatched(orientation, rotated_up, oriented_up);
    components[0] = pitch;
    components[1] = std::atan2(oriented_up.x, oriented_up.y);
    state->native_set_float_fields(vector_handle, VECTOR_COMPONENT_COUNT, &native.vector3f_fields.x, components.data());
    state->native_method = nullptr;
}

void experimental_init_vcs(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    state->native_pop_reference();
    state->native_method = nullptr;
}

void experimental_matrix_to_quaternion(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = *static_cast<Experimental const*>(method->native_data);
    auto const quaternion_handle = state->native_pop_reference();
    auto const matrix_handle = state->native_pop_reference();
    if (matrix_handle != 0 && quaternion_handle != 0) {
        auto const matrix = native.read_matrix(state, matrix_handle);
        engine::Quaternion<float> result;
        result.set_from_matrix4x4(matrix);
        write_quaternion(state, quaternion_handle, native, result);
    }
    state->native_method = nullptr;
}

void experimental_quaternion_to_matrix(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = *static_cast<Experimental const*>(method->native_data);
    auto const matrix_handle = state->native_pop_reference();
    auto const quaternion_handle = state->native_pop_reference();
    if (matrix_handle != 0 && quaternion_handle != 0) {
        auto const array = native.elements_array(state, matrix_handle);
        auto matrix = state->object_field<engine::Matrix4x4<float>>(array, array_elements_word);
        auto const quaternion = native.read_quaternion(state, quaternion_handle);
        quaternion.to_matrix4x4(matrix);
        set_matrix(state, array, matrix);
    }
    state->native_method = nullptr;
}

void experimental_slerp_shortest_arc(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = *static_cast<Experimental const*>(method->native_data);
    auto const to_handle = state->native_pop_reference();
    auto const from_handle = state->native_pop_reference();
    auto const fraction = state->native_pop_float();
    auto const result_handle = state->native_pop_reference();
    if (result_handle != 0 && from_handle != 0 && to_handle != 0) {
        auto const from = native.read_quaternion(state, from_handle);
        auto const to = native.read_quaternion(state, to_handle);
        engine::Quaternion<float> result;
        result.slerp_shortest(fraction, from, to);
        write_quaternion(state, result_handle, native, result);
    }
    state->native_method = nullptr;
}

void experimental_get_telemetry_custom_bool(VMState* state) {
    auto const index = static_cast<std::uint32_t>(state->native_pop_int());
    std::int32_t value = 0;
    if (index < TELEMETRY_CUSTOM_VALUE_COUNT) {
        auto& lock = telemetry_request_lock();
        lock.lock();
        value = telemetry_custom_bool_values[index];
        lock.unlock();
    }
    state->native_push_int(value);
}

void experimental_get_telemetry_custom_float(VMState* state) {
    auto const index = static_cast<std::uint32_t>(state->native_pop_int());
    float value = 0.0f;
    if (index < TELEMETRY_CUSTOM_VALUE_COUNT) {
        auto& lock = telemetry_request_lock();
        lock.lock();
        value = telemetry_custom_float_values[index];
        lock.unlock();
    }
    state->native_push_float(value);
}

void experimental_update_vcs_audio(VMState* state) {
    state->native_pop_int();
    state->native_pop_int();
    state->native_pop_int();
    state->native_pop_int();
    state->native_pop_reference();
}

void experimental_update_vcs_tex(VMState* state) {
    auto const destination = state->native_pop_reference();
    state->native_pop_int();
    state->native_pop_int();
    auto const source = state->native_pop_reference();
    state->native_pop_reference();
    auto const locked_source = state->native_lock_object(source);
    auto const locked_destination = state->native_lock_object(destination);
}

void experimental_get_bone_index(VMState* state) {
    auto const name_handle = state->native_pop_reference();
    auto const entity = state->native_pop_int();
    std::string name;
    state->native_get_utf8_string(name_handle, &name);
    std::int32_t index = -1;
    if (auto* const instance = scene_object_instance_for_entity(state, entity); instance != nullptr) {
        SimulationLock const lock;
        index = instance->bone_index(name);
    }
    state->native_push_int(index);
}

void experimental_get_seat_count(VMState* state) {
    auto const car_index = state->native_pop_int();
    auto const train_index = state->native_pop_int();
    auto const entity = state->native_pop_int();
    std::int32_t seat_count = -1;
    if (train_index >= 0 && car_index >= 0) {
        if (auto* const coaster = coaster_for_entity(state, static_cast<std::uint32_t>(entity)); coaster != nullptr) {
            SimulationLock const lock;
            if (train_index < static_cast<std::int32_t>(coaster->trains.size())) {
                auto const& train = *coaster->trains[static_cast<std::size_t>(train_index)];
                if (car_index < static_cast<std::int32_t>(train.cars.size())) {
                    seat_count = static_cast<std::int32_t>(train.car_at(car_index).view_points.size());
                }
            }
        }
    }
    state->native_push_int(seat_count);
}

void experimental_set_bone_rotation(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = *static_cast<Experimental const*>(method->native_data);
    auto const rotation_handle = state->native_pop_reference();
    auto const bone = state->native_pop_int();
    auto const entity = state->native_pop_int();
    if (rotation_handle == 0) {
        state->throw_null_pointer_exception(state->instruction_pointer);
    }
    auto const euler = state->object_field<engine::Vector3<float>>(rotation_handle, native.vector3f_fields.x.word);
    AxisAngle rotation;
    rotation.euler_rotation_to_axis_angle(euler.x, euler.y, euler.z);
    if (auto* const instance = scene_object_instance_for_entity(state, entity); instance != nullptr) {
        SimulationLock const lock;
        instance->set_scene_object_bone_rotation(bone, rotation);
    }
    state->native_method = nullptr;
}

void experimental_get_vr_hand_controllers(VMState* state, RuntimeMethod const* method) {
    constexpr std::uint32_t first_button_flag = 0x20;
    state->native_method = method;
    auto const& native = *static_cast<Experimental const*>(method->native_data);
    auto const second_vector = state->native_pop_reference();
    auto const first_vector = state->native_pop_reference();
    auto const fourth_matrix = state->native_pop_reference();
    auto const third_matrix = state->native_pop_reference();
    auto const second_matrix = state->native_pop_reference();
    auto const first_matrix = state->native_pop_reference();
    auto* const views = play_views_instance();
    std::uint32_t result = 0;
    if (views != nullptr) {
        auto const* const setup = &views->camera_setup;
        auto const frame = setup->head_mounted_frame;
        auto const flags = static_cast<std::uint32_t>(frame);
        auto const first_tracked = has_flag(frame, engine::VirtualRealityFrameFlag::left_pose);
        auto const second_tracked = has_flag(frame, engine::VirtualRealityFrameFlag::right_pose);
        auto const shifted = flags >> 6;
        auto first = flags & 0x1c;
        first = (first & ~(7u << 13)) | ((shifted & 7u) << 13);
        first |= (flags & first_button_flag) != 0 ? 0x1001u : 1u;
        if (!first_tracked) {
            first = 0;
        }
        auto const upper = flags >> 14;
        auto second = shifted & 0xc0u;
        second = (second & ~(0xfu << 16)) | ((upper & 0xfu) << 16);
        second |= has_flag(frame, engine::VirtualRealityFrameFlag::right_first_button) ? 0x22u : 2u;
        second |= first;
        result = second_tracked ? second : first;
        if (!first_tracked) {
            if (first_matrix != 0) {
                set_identity(state, native.elements_array(state, first_matrix));
            }
            if (second_matrix != 0) {
                set_identity(state, native.elements_array(state, second_matrix));
            }
        } else if ((first_matrix | second_matrix) != 0) {
            auto const combined = setup->camera * setup->head_mounted_poses[0].matrix;
            if (first_matrix != 0) {
                auto const array = native.elements_array(state, first_matrix);
                auto matrix = state->object_field<engine::Matrix4x4<float>>(array, array_elements_word);
                engine::convert_to_matrix4x4(combined, matrix);
                set_matrix(state, array, matrix);
            }
            if (second_matrix != 0) {
                auto const array = native.elements_array(state, second_matrix);
                auto const calibrated = setup->head_view * combined;
                auto matrix = state->object_field<engine::Matrix4x4<float>>(array, array_elements_word);
                engine::convert_to_matrix4x4(calibrated, matrix);
                set_matrix(state, array, matrix);
            }
        }
        if (!second_tracked) {
            if (third_matrix != 0) {
                set_identity(state, native.elements_array(state, third_matrix));
            }
            if (fourth_matrix != 0) {
                set_identity(state, native.elements_array(state, fourth_matrix));
            }
        } else if ((third_matrix | fourth_matrix) != 0) {
            auto const combined = setup->camera * setup->head_mounted_poses[1].matrix;
            if (third_matrix != 0) {
                auto const array = native.elements_array(state, third_matrix);
                auto matrix = state->object_field<engine::Matrix4x4<float>>(array, array_elements_word);
                engine::convert_to_matrix4x4(combined, matrix);
                set_matrix(state, array, matrix);
            }
            if (fourth_matrix != 0) {
                auto const array = native.elements_array(state, fourth_matrix);
                auto const calibrated = setup->head_view * combined;
                auto matrix = state->object_field<engine::Matrix4x4<float>>(array, array_elements_word);
                engine::convert_to_matrix4x4(calibrated, matrix);
                set_matrix(state, array, matrix);
            }
        }
        if (first_vector != 0) {
            auto const values = first_tracked ? controller_inputs(setup->head_mounted_poses[0]) : std::array<float, 4>{};
            state->native_set_float_fields(first_vector, 4, &native.vector4f_fields.x, values.data());
        }
        if (second_vector != 0) {
            auto const values = second_tracked ? controller_inputs(setup->head_mounted_poses[1]) : std::array<float, 4>{};
            state->native_set_float_fields(second_vector, 4, &native.vector4f_fields.x, values.data());
        }
    }
    state->native_push_int(static_cast<std::int32_t>(result));
    state->native_method = nullptr;
}
}
