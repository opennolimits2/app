#include "engine/virtual_reality_device.hpp"

#include "engine/allege.hpp"
#include "engine/graph_tools.hpp"
#include "engine/log_function.hpp"
#include "engine/renderer.hpp"
#include "engine/stereo_view_setup.hpp"
#include "engine/system.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <optional>
#include <utility>

namespace engine {
namespace {
struct SimulatedHeadMountedDisplay {
    char const* name = nullptr;
    gui::Size render_target_size;
};

constexpr std::array<SimulatedHeadMountedDisplay, 9> SIMULATED_HEAD_MOUNTED_DISPLAYS = {{
    {.name = "Oculus DK1", .render_target_size = {.width = 0x500, .height = 0x320}},
    {.name = "Oculus DK2", .render_target_size = {.width = 0x49e, .height = 0x5b8}},
    {.name = "Oculus CV1", .render_target_size = {.width = 0x438, .height = 0x4b0}},
    {.name = "Oculus Rift S", .render_target_size = {.width = 0x670, .height = 0x6f0}},
    {.name = "Meta Quest", .render_target_size = {.width = 0x820, .height = 0x830}},
    {.name = "Meta Quest 2 (Min)", .render_target_size = {.width = 0x4c0, .height = 0x4c0}},
    {.name = "Meta Quest 2 (Max)", .render_target_size = {.width = 0xa90, .height = 0xab0}},
    {.name = "Meta Quest 3 (0.7)", .render_target_size = {.width = 0x570, .height = 0x5d0}},
    {.name = "Meta Quest 3", .render_target_size = {.width = 0x810, .height = 0x8a0}},
}};

std::uint8_t simulated_head_mounted_display = 0;
}

VirtualRealityDevice::VirtualRealityDevice() : event_semaphore(INT32_MAX, 0) {
    for (auto& tracked_pose : tracked_poses) {
        tracked_pose.pose.matrix = Matrix4x3rm<float>::identity();
        tracked_pose.previous_matrix = Matrix4x3rm<float>::identity();
    }
    eye_frames[0] = Matrix4x3rm<float>::identity();
    eye_frames[1] = Matrix4x3rm<float>::identity();
}

VirtualRealityDevice::~VirtualRealityDevice() {
    thread.reset();
}

void VirtualRealityDevice::start_thread() {
    if (thread != nullptr) {
        return;
    }
    events.clear();
    std::function<void()> const function = std::bind(&VirtualRealityDevice::thread_main, this);
    thread = std::make_unique<Thread>(function);
    thread->set_priority(ThreadPriority::normal);
    thread->start();
}

void VirtualRealityDevice::stop_thread() {
    if (thread == nullptr) {
        return;
    }
    if (activation_pending) {
        activation_pending = false;
        activation_semaphore.wait();
        thread_activation();
    }
    HeadMountedDisplayEvent const quit_event = {.type = HeadMountedDisplayEventType::quit};
    push_event(&quit_event);
    thread->join();
    thread.reset();
    events.clear();
}

void VirtualRealityDevice::thread_main() {
    using Type = HeadMountedDisplayEventType;
    std::uint64_t pending_texture_name = 0;
    auto last_tick = static_cast<std::uint32_t>(System::milliseconds());
    auto loading_state = LoadingScreenState::none;
    event_semaphore.wait();
    event_lock.lock();
    while (true) {
        ASSERT(!events.empty());
        auto const command = events.front();
        events.erase(events.begin());
        event_lock.unlock();
        auto state = LoadingScreenState::left;
        auto runs_loading_screen = true;
        auto has_texture = false;
        auto handled = false;
        switch (command.type) {
        case Type::quit:
            return;
        case Type::tick: {
            auto const now = static_cast<std::uint32_t>(System::milliseconds());
            thread_tick(now, now - last_tick);
            last_tick = now;
            handled = true;
            break;
        }
        case Type::activate:
            log_at_level(LogLevel::verbose)("EnterLoadingScreenMode...\n");
            overlay_visible = false;
            state = LoadingScreenState::entered;
            break;
        case Type::deactivate:
            break;
        case Type::loading_frame:
            runs_loading_screen = loading_state != LoadingScreenState::none;
            state = loading_state;
            break;
        case Type::eye_effect:
            if (loading_state == LoadingScreenState::none) {
                eye_effect_semaphore.post();
                loading_state = LoadingScreenState::none;
                handled = true;
                break;
            }
            pending_texture_name = command.texture_name;
            has_texture = true;
            state = loading_state;
            break;
        case Type::thread_texture:
            thread_texture(command.texture_name);
            activation_semaphore.post();
            handled = true;
            break;
        default:
            handled = true;
            break;
        }
        if (!handled && state != LoadingScreenState::none && runs_loading_screen) {
            loading_screen(state, has_texture, &pending_texture_name);
            if (has_texture) {
                eye_effect_semaphore.post();
                pending_texture_name = 0;
            }
            if (state == LoadingScreenState::left) {
                deactivation_semaphore.post();
                loading_state = LoadingScreenState::none;
                log_at_level(LogLevel::verbose)("LeaveLoadingScreenMode...\n");
                overlay_visible = false;
            } else {
                System::sleep(6u);
                HeadMountedDisplayEvent const loading_frame_event = {.type = Type::loading_frame};
                push_event(&loading_frame_event);
                loading_state = LoadingScreenState::running;
            }
        }
        event_semaphore.wait();
        event_lock.lock();
    }
}

void VirtualRealityDevice::set_render_target_size(gui::Size const* recommended_size) {
    if ((recommended_size->width | recommended_size->height) == 0) {
        render_target_size = *recommended_size;
        return;
    }
    auto const simulated = static_cast<std::uint32_t>(simulated_head_mounted_display) - 1;
    if (simulated >= SIMULATED_HEAD_MOUNTED_DISPLAYS.size()) {
        render_target_size = *recommended_size;
        return;
    }
    auto const& display = SIMULATED_HEAD_MOUNTED_DISPLAYS[simulated];
    render_target_size = display.render_target_size;
    log_at_level(LogLevel::detail)("Simulating %s with %dx%d\n", display.name, display.render_target_size.width, display.render_target_size.height);
}

bool VirtualRealityDevice::requires_context_locking() {
    return false;
}

void VirtualRealityDevice::release_context() {
    graphics_api = VirtualRealityGraphicsApi::none;
}

void VirtualRealityDevice::after_present() {
}

void VirtualRealityDevice::post_create() {
}

bool VirtualRealityDevice::present() const {
    return false;
}

void VirtualRealityDevice::set_performance_hud(bool) {
}

void VirtualRealityDevice::vibrate(float, float, float, float, float, float) {
}

std::int32_t VirtualRealityDevice::poll_event() {
    return 1;
}

void VirtualRealityDevice::thread_tick(std::uint32_t, std::uint32_t) {
}

void VirtualRealityDevice::thread_texture(std::uint64_t) {
}

void VirtualRealityDevice::loading_screen(LoadingScreenState, bool, std::uint64_t const*) {
}

void VirtualRealityDevice::thread_activation() {
}

void VirtualRealityDevice::activated() {
}

void VirtualRealityDevice::deactivated() {
}

void VirtualRealityDevice::submit_asynchronous_eye(RendererContext*, std::uint64_t const*, std::int32_t) {
}

namespace {
constexpr std::uint32_t POSE_TIMEOUT_MILLISECONDS = 3001;
}

Matrix4x3rm<float> VirtualRealityDevice::orientation() const {
    Matrix4x3rm<float> pose;
    GraphTools::slerp_frames(pose, eye_frames[0], eye_frames[1], 0.5f);
    return pose;
}

void VirtualRealityDevice::push_event(HeadMountedDisplayEvent const* event) {
    using Type = HeadMountedDisplayEventType;
    event_lock.lock();
    auto const type = event->type;
    if (!events.empty()) {
        if (type == Type::tick || type == Type::loading_frame) {
            for (auto const& queued : events) {
                if (queued.type == type) {
                    event_lock.unlock();
                    return;
                }
            }
        }
        auto const replaced_type = type == Type::deactivate || type == Type::eye_effect ? Type::loading_frame : Type::none;
        auto& newest = events.back();
        if (newest.type == replaced_type) {
            newest = *event;
            event_lock.unlock();
            return;
        }
    }
    events.emplace_back(*event);
    event_lock.unlock();
    event_semaphore.post();
}

void VirtualRealityDevice::eye_setup(Matrix4x3rm<float>* views, Vector4<float>* tangents) const {
    if (views != nullptr) {
        views[0] = eye_frames[0];
        views[1] = eye_frames[1];
    }
    if (tangents != nullptr) {
        tangents[0] = eye_tangents[0];
        tangents[1] = eye_tangents[1];
    }
}

std::optional<HeadMountedFrame> VirtualRealityDevice::frame_at(std::uint32_t milliseconds) {
    if (!is_tracking()) {
        return std::nullopt;
    }
    auto const current_frame = [this] {
        return HeadMountedFrame{.frame = frame_flags, .first_pose = tracked_poses[0].pose, .second_pose = tracked_poses[1].pose};
    };
    auto& flags = frame_flags;
    auto& first = tracked_poses[0];
    auto& second = tracked_poses[1];
    auto const& first_matrix = first.pose.matrix;
    auto const& second_matrix = second.pose.matrix;
    if (has_flag(flags, VirtualRealityFrameFlag::left_pose)) {
        if (first_matrix != first.previous_matrix) {
            first.previous_matrix = first_matrix;
            first.changed_milliseconds = milliseconds;
        } else if (milliseconds - first.changed_milliseconds >= POSE_TIMEOUT_MILLISECONDS) {
            flags &= ~VirtualRealityFrameFlag::left_pose;
        }
    }
    if (!has_flag(flags, VirtualRealityFrameFlag::right_pose)) {
        return std::nullopt;
    }
    if (second_matrix != second.previous_matrix) {
        second.previous_matrix = second_matrix;
        second.changed_milliseconds = milliseconds;
        return current_frame();
    }
    if (milliseconds - second.changed_milliseconds < POSE_TIMEOUT_MILLISECONDS) {
        return std::nullopt;
    }
    flags &= ~VirtualRealityFrameFlag::right_pose;
    return current_frame();
}

void VirtualRealityDevice::set_active(bool active_state) {
    if (active == active_state) {
        return;
    }
    active = active_state;
    if (active_state) {
        activated();
        if (asynchronous != AsynchronousMode::queued) {
            return;
        }
        thread->set_priority(ThreadPriority::highest);
        if (activation_pending) {
            activation_pending = false;
            activation_semaphore.wait();
            thread_activation();
        }
        HeadMountedDisplayEvent const event = {.type = HeadMountedDisplayEventType::activate};
        push_event(&event);
        return;
    }
    if (asynchronous == AsynchronousMode::queued) {
        HeadMountedDisplayEvent const event = {.type = HeadMountedDisplayEventType::deactivate};
        push_event(&event);
        deactivation_semaphore.wait();
        thread->set_priority(ThreadPriority::normal);
    }
    deactivated();
}

void VirtualRealityDevice::submit_eye_effect(RendererContext* context, std::uint64_t const* texture_name, HeadMountedDisplayEye eye, std::int32_t flags) {
    if (!active) {
        return submit_eye(context, texture_name, eye, flags);
    }
    if (asynchronous == AsynchronousMode::direct) {
        return submit_asynchronous_eye(context, texture_name, flags);
    }
    if (asynchronous != AsynchronousMode::queued) {
        return submit_eye(context, texture_name, eye, flags);
    }
    if (eye != HeadMountedDisplayEye::right && eye != HeadMountedDisplayEye::none) {
        return;
    }
    auto const acquired = context->unlock_completely();
    HeadMountedDisplayEvent const event = {
        .type = HeadMountedDisplayEventType::eye_effect,
        .texture_name = *texture_name,
        .flags = static_cast<std::uint8_t>(flags),
    };
    push_event(&event);
    eye_effect_semaphore.wait();
    context->relock(acquired);
}
}
