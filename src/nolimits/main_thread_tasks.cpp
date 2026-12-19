#include "nolimits/main_application.hpp"

#include "engine/engine_initialization.hpp"
#include "engine/file_system.hpp"
#include "engine/frame_buffer.hpp"
#include "engine/occlusion_culling.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/system.hpp"
#include "nolimits/main.hpp"
#include "nolimits/park_session.hpp"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <utility>
#include <vector>

namespace nolimits {
void MainThreadTasks::run_update_tasks() {
    if (std::atomic_ref{pending_update_tasks}.load(std::memory_order_acquire) == 0) {
        return;
    }
    mutex.acquire();
    std::swap(queued_update_tasks, running_update_tasks);
    mutex.release();
    if (running_update_tasks.empty()) {
        return;
    }
    std::uint64_t run_count = 0;
    for (auto& task : running_update_tasks) {
        task.function();
        ++run_count;
    }
    running_update_tasks.clear();
    std::atomic_ref{pending_update_tasks}.fetch_sub(run_count, std::memory_order_acq_rel);
}

void MainThreadTasks::run_render_tasks(engine::RendererContext* context) {
    if (std::atomic_ref{pending_render_tasks}.load(std::memory_order_acquire) == 0) {
        return;
    }
    mutex.acquire();
    std::swap(queued_render_tasks, running_render_tasks);
    mutex.release();
    if (running_render_tasks.empty()) {
        return;
    }
    std::uint64_t run_count = 0;
    for (auto& task : running_render_tasks) {
        task.function(context);
        ++run_count;
    }
    running_render_tasks.clear();
    std::atomic_ref{pending_render_tasks}.fetch_sub(run_count, std::memory_order_acq_rel);
}

void MainThreadTasks::discard_pending_tasks() {
    mutex.acquire();
    std::swap(queued_update_tasks, running_update_tasks);
    std::swap(queued_render_tasks, running_render_tasks);
    mutex.release();
    std::atomic_ref{pending_update_tasks}.fetch_sub(running_update_tasks.size(), std::memory_order_acq_rel);
    running_update_tasks.clear();
    std::atomic_ref{pending_render_tasks}.fetch_sub(running_render_tasks.size(), std::memory_order_acq_rel);
    running_render_tasks.clear();
}

namespace {
constexpr std::int32_t MAIN_THREAD_TASKS_SPIN_COUNT = 4000;
}

MainThreadTasks::MainThreadTasks() : mutex(MAIN_THREAD_TASKS_SPIN_COUNT) {}
}
