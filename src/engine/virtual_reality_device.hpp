#pragma once

#include "engine/flags.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/lightweight_semaphore.hpp"
#include "engine/matrix.hpp"
#include "engine/semaphore.hpp"
#include "engine/spin_lock.hpp"
#include "engine/thread.hpp"
#include "engine/vector.hpp"
#include "engine/head_mounted_pose.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <optional>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {
struct RendererContext;

enum class HeadMountedDisplayEventType : std::uint8_t {
    none = 0,
    quit = 1,
    tick = 2,
    activate = 3,
    deactivate = 4,
    loading_frame = 5,
    eye_effect = 6,
    thread_texture = 7,
};

enum class VirtualRealityFrameFlag : std::uint32_t {
    left_pose = 0x1,
    left_skeleton = 0x2,
    left_first_button = 0x4,
    left_second_button = 0x8,
    open_menu = 0x10,
    right_pose = 0x200,
    right_skeleton = 0x400,
    right_first_button = 0x800,
    right_second_button = 0x1000,
    recenter = 0x2000,
    next_seat = 0x1000000,
    next_car = 0x2000000,
    next_train = 0x4000000,
    enter_exit_ride = 0x8000000,
    change_view_mode = 0x10000000,
};
}

template <>
inline constexpr bool is_flag_enum<engine::VirtualRealityFrameFlag> = true;

namespace engine {

enum class HeadMountedDisplayEye : std::int32_t {
    left = 0,
    right = 1,
    none = 2,
};

enum class LoadingScreenState : std::uint8_t {
    none = 0,
    entered = 1,
    running = 2,
    left = 3,
};

struct HeadMountedDisplayEvent {
    HeadMountedDisplayEventType type = HeadMountedDisplayEventType::activate;
    std::uint64_t texture_name = 0;
    std::uint8_t flags = 0;
};

struct HeadMountedTrackedPose {
    HeadMountedPose pose;
    Matrix4x3rm<float> previous_matrix;
    std::uint32_t changed_milliseconds = 0;
};

enum class VirtualRealityGraphicsApi : std::uint8_t {
    none = 0,
    direct3d11 = 1,
    opengl = 2,
};

enum class VirtualRealityDeviceType : std::int32_t {
    oculus = 0,
    open_vr = 1,
    open_xr = 2,
};

enum class AsynchronousMode : std::uint8_t {
    synchronous = 0,
    queued = 1,
    direct = 2,
};

struct HeadMountedFrame;

struct VirtualRealityDevice {
    VirtualRealityFrameFlag frame_flags = {};
    std::array<HeadMountedTrackedPose, 2> tracked_poses{};
    std::atomic<bool> user_present = false;
    std::array<Vector4<float>, 2> eye_tangents{};
    std::array<Matrix4x3rm<float>, 2> eye_frames{};
    gui::Size render_target_size;
    std::int32_t gui_width = 0;
    std::int32_t gui_height = 0;
    VirtualRealityGraphicsApi graphics_api = VirtualRealityGraphicsApi::none;
    AsynchronousMode asynchronous = AsynchronousMode::synchronous;
    bool active = false;
    bool overlay_visible = false;
    bool activation_pending = false;
    std::unique_ptr<Thread> thread;
    SpinLock event_lock;
    std::vector<HeadMountedDisplayEvent> events;
    Semaphore event_semaphore;
    LightweightSemaphore activation_semaphore;
    LightweightSemaphore deactivation_semaphore;
    LightweightSemaphore eye_effect_semaphore;

    VirtualRealityDevice();
    virtual ~VirtualRealityDevice();
    void eye_setup(Matrix4x3rm<float>* views, Vector4<float>* tangents) const;
    std::optional<HeadMountedFrame> frame_at(std::uint32_t milliseconds);
    void set_active(bool active_state);
    virtual char const* name() const = 0;
    virtual VirtualRealityDeviceType device_type() const = 0;
    virtual bool detect() = 0;
    virtual bool open(std::string* error, bool timedemo) = 0;
    virtual bool requires_context_locking();
    virtual void release_context();
    virtual void after_present();
    virtual void recenter() = 0;
    virtual void post_create();
    virtual bool is_tracking() const = 0;
    virtual bool present() const;
    virtual void set_performance_hud(bool visible);
    virtual void vibrate(float left_frequency, float left_amplitude, float left_duration, float right_frequency, float right_amplitude,
                         float right_duration);
    virtual std::int32_t poll_event();
    virtual bool begin_frame() = 0;
    virtual void end_frame() = 0;
    virtual void thread_tick(std::uint32_t now, std::uint32_t elapsed);
    virtual void thread_texture(std::uint64_t texture_name);
    virtual void loading_screen(LoadingScreenState state, bool has_texture, std::uint64_t const* texture_name);
    virtual void thread_activation();
    virtual void activated();
    virtual void deactivated();
    virtual void submit_eye(RendererContext* context, std::uint64_t const* texture_name, HeadMountedDisplayEye eye, std::int32_t flags) = 0;
    virtual void submit_asynchronous_eye(RendererContext* context, std::uint64_t const* texture_name, std::int32_t flags);

    Matrix4x3rm<float> orientation() const;
    void push_event(HeadMountedDisplayEvent const* event);
    void start_thread();
    void stop_thread();
    void thread_main();
    void set_render_target_size(gui::Size const* recommended_size);
    void submit_eye_effect(RendererContext* context, std::uint64_t const* texture_name, HeadMountedDisplayEye eye, std::int32_t flags);
};
}
