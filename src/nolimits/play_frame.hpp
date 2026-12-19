#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {
struct JobState;
struct StereoViewSetup;
struct TimeService;
}

namespace engine::nlvm {
struct VirtualMachine;
}

namespace nolimits {
enum class ScriptRunSelection;
struct Play;
struct PlayViews;
struct NLTrain;

struct ControllerVibration;

void show_ride_hint();
void set_cursor_hidden(bool hidden);
bool& cursor_hidden();
void set_listener_train(NLTrain* train);
void set_controller_vibration(float first_motor, float second_motor);
void flush_pending_effect_callbacks();
void enqueue_pending_effect_callbacks(std::vector<engine::IntrusivePointer<engine::RefObject>>& callbacks);
void flush_telemetry_commands();
void script_runner_begin(void* runner);
bool script_runner_run(void* runner, std::vector<engine::IntrusivePointer<engine::nlvm::VirtualMachine>>& queue, std::int32_t honors_wait_time, engine::JobState* job,
                       ScriptRunSelection selection, std::int32_t resets_statistics);
void script_runner_end(void* runner, std::int32_t forces_worker_wake);
void script_runner_flush(void* runner, std::vector<engine::IntrusivePointer<engine::nlvm::VirtualMachine>>& queue);
void update_depth_of_field_parameters();

inline bool hot_reload_pending = false;
inline float depth_of_field_distance = 0.0f;
inline float depth_of_field_velocity = 0.0f;
inline bool simulation_paused_flag = false;
inline double fixed_step_duration = 0.0;
}
