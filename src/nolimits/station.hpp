#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {

struct NLSection;
struct StationGatesDevice;
struct StationPlatformDevice;
struct NLTrain;
enum class DeviceMotion;
struct TrainOnSection;

enum class StationState {
    idle,
    train_entering_forward,
    train_entering_backward,
    train_centering,
    train_centering_fallback,
    train_entered,
    opening_harness,
    unloading,
    opening_gates,
    boarding,
    closing_gates,
    closing_harness,
    closing_harness_in_progress,
    checking_harness,
    locking_seats,
    unlocking_seats,
    opening_platform,
    closing_platform,
    waiting_for_clear_block,
    waiting_for_other_stations,
    waiting_for_advance,
    manual_dispatch_waiting_for_clear,
    manual_dispatch_waiting_for_dispatch,
    manual_dispatch_waiting_for_advance,
};

enum class StationRequest {
    manual_dispatch,
    automatic_dispatch,
    dispatch,
    open_gates,
    close_gates,
    open_harness,
    close_harness,
    engage_platform,
    disengage_platform,
    unlock_flyer_car,
    lock_flyer_car,
};

enum class StationControlQuery {
    automatic_dispatch_active = 0,
    dispatch_enabled = 1,
    gates_open_enabled = 2,
    gates_open_active = 3,
    gates_close_enabled = 4,
    gates_close_active = 5,
    harness_open_enabled = 6,
    harness_open_active = 7,
    harness_close_enabled = 8,
    harness_close_active = 9,
    platform_engage_enabled = 10,
    platform_engage_active = 11,
    platform_disengage_enabled = 12,
    platform_disengage_active = 13,
    flyer_car_unlock_enabled = 14,
    flyer_car_unlock_active = 15,
    flyer_car_lock_enabled = 16,
    flyer_car_lock_active = 17,
};

struct StationStateMachine {
    NLSection* section = nullptr;
    TrainOnSection const* train_on_section = nullptr;
    NLTrain* train = nullptr;
    double centering_tolerance = 0;
    double center_offset = 0;
    float entered_wait_time = 0;
    float state_time = 0;
    float harness_check_time = 0;
    float boarding_time = 0;
    float synchronization_wait_limit = 0;
    std::uint32_t state_steps = 0;
    StationState state = StationState::idle;
    bool automatic_dispatch = false;
    bool gentle_centering = false;
    bool centering_forward = false;
    bool force_fallback_centering = false;
    bool ready_at_synchronizer = false;
    bool has_flyer_cars = false;

    explicit StationStateMachine(NLSection* owner);
    void update(float time_step);
    void start_loading_times();
    bool ready_for_dispatch(bool check_harness) const;
    void continue_after_platform_closed();
    void continue_after_harness_check();
    void continue_after_seats_locked();
    void detect_flyer_cars();
    void start_with_train(TrainOnSection const* entry);

    void start_centering(TrainOnSection const* entry, bool use_fallback);
    void start_fallback_centering(bool silent);
    void enter_forward(TrainOnSection const* entry);
    void enter_backward(TrainOnSection const* entry);
    void clear_block_found();
    void wait_for_advance();
    void release_train();
    void reset_and_leave_synchronizer();
    bool is_waiting_for_clear_block() const;
    bool is_waiting_for_other_stations() const;
    bool is_waiting_for_advance() const;
    void describe_state(std::string* text) const;
    void return_to_waiting_for_clear_block();
    void reset();
    bool can_dispatch_manually() const;
    bool apply_request(StationRequest request);
    bool control_state(StationControlQuery query) const;
    void center_train();
    void center_train_fallback();
    void leave_station_synchronizer();
    void join_station_synchronizer();
    bool awaiting_manual_request(std::uint32_t last_state_offset) const;

private:
    double train_center_offset() const;
    void center_train_with_transport(double offset);
    void center_train_without_transport(double offset);
    static bool platform_blocks(StationPlatformDevice* platform, double position, DeviceMotion blocking_motion);
    static bool gates_in_motion_or_open(StationGatesDevice const* gates);
};

}
