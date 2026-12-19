#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {


enum class SectionNodeKey {
    station_is_waiting_for_clear_block = 1,
    station_set_next_block_clear = 2,
    station_set_next_block_occupied = 3,
    station_is_waiting_for_advance = 4,
    station_leaving = 5,
    train_on_section_index = 6,
    brake_off = 7,
    brake_on = 8,
    transport_off = 9,
    transport_standard_forward = 10,
    transport_standard_backward = 11,
    brake_trim = 12,
    transport_standard_forward_depending_on_brake = 13,
    transport_standard_backward_depending_on_brake = 14,
    is_train_before_brake_trigger = 15,
    is_train_behind_brake_trigger = 16,
    transport_launch_forward = 17,
    transport_launch_backward = 18,
    brake_complete_stop = 19,
    brake_wait_time = 20,
    station_entering = 21,
    is_station = 22,
    lift_forward = 23,
    lift_backward = 24,
    lift_off = 25,
    is_train_front_within_distance_of_section_end = 26,
    is_train_rear_within_distance_of_section_start = 27,
    trains_on_section_mask = 28,
    is_train_before_section_center = 32,
    is_train_behind_section_center = 33,
    is_train_before_lift_trigger = 34,
    is_train_behind_lift_trigger = 35,
    gates_position = 36,
    platform_position = 37,
    transport_speed = 38,
    brake_active = 39,
    lift_speed = 40,
    lift_forward_idle = 41,
    has_lift = 42,
    station_manual_dispatch = 44,
    station_dispatch = 45,
    dispatch_enabled = 46,
    station_unlock_flyer_car = 47,
    harness_open_enabled = 48,
    station_lock_flyer_car = 49,
    harness_close_enabled = 50,
    station_open_gates = 51,
    gates_open_enabled = 52,
    station_close_gates = 53,
    gates_close_enabled = 54,
    station_engage_platform = 55,
    platform_engage_enabled = 56,
    station_disengage_platform = 57,
    platform_disengage_enabled = 58,
    station_open_harness = 59,
    flyer_car_unlock_enabled = 60,
    station_close_harness = 61,
    flyer_car_lock_enabled = 62,
    harness_open_active = 63,
    harness_close_active = 64,
    gates_open_active = 65,
    gates_close_active = 66,
    platform_engage_active = 67,
    platform_disengage_active = 68,
    flyer_car_lock_active = 69,
    flyer_car_unlock_active = 70,
};

struct SectionNodeValue {
    double real = 0;
    std::int32_t integer = 0;
};

}
