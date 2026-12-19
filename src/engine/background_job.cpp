#include "engine/background_job.hpp"

#include "engine/allege.hpp"
#include "engine/background_job_runnable.hpp"
#include "engine/fatal_error.hpp"
#include "engine/func_background_job.hpp"
#include "engine/job_state.hpp"
#include "engine/system.hpp"
#include "engine/thread.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

namespace engine {
namespace {
std::array<std::unique_ptr<Thread>, 16> background_job_threads;
constexpr std::size_t URGENT_QUEUE = 0;
constexpr std::size_t SHARED_QUEUE = 1;
constexpr std::size_t RELAXED_QUEUE = 2;
constexpr std::int32_t PRIVATE_QUEUE_LIMIT = 4;
constexpr std::int32_t SHARED_QUEUE_LIMIT = 8;

std::int32_t add_load(std::size_t queue, std::int32_t amount) {
    return std::atomic_ref{background_queue_loads()[queue]}.fetch_add(amount, std::memory_order_acq_rel);
}

std::size_t choose_queue(BackgroundJobPriority priority) {
    if (priority == BackgroundJobPriority::relaxed) {
        if (add_load(RELAXED_QUEUE, 1) < PRIVATE_QUEUE_LIMIT) {
            return RELAXED_QUEUE;
        }
        if (add_load(SHARED_QUEUE, 1) < SHARED_QUEUE_LIMIT) {
            add_load(RELAXED_QUEUE, -1);
            return SHARED_QUEUE;
        }
        add_load(SHARED_QUEUE, -1);
        return RELAXED_QUEUE;
    }
    if (priority == BackgroundJobPriority::urgent) {
        if (add_load(URGENT_QUEUE, 1) < PRIVATE_QUEUE_LIMIT) {
            return URGENT_QUEUE;
        }
        if (add_load(SHARED_QUEUE, 1) < SHARED_QUEUE_LIMIT) {
            add_load(URGENT_QUEUE, -1);
            return SHARED_QUEUE;
        }
        add_load(SHARED_QUEUE, -1);
        return URGENT_QUEUE;
    }
    add_load(SHARED_QUEUE, 1);
    return SHARED_QUEUE;
}

struct BackgroundThreadGroup {
    std::size_t queue = 0;
    std::size_t count = 0;
    ThreadPriority priority = ThreadPriority::normal;
};

constexpr std::array<BackgroundThreadGroup, 3> BACKGROUND_THREAD_GROUPS = {{
    {.queue = URGENT_QUEUE, .count = 4, .priority = ThreadPriority::normal},
    {.queue = SHARED_QUEUE, .count = 8, .priority = ThreadPriority::low},
    {.queue = RELAXED_QUEUE, .count = 4, .priority = ThreadPriority::lowest},
}};

bool background_jobs_stopped() {
    return (std::atomic_ref{background_jobs_running()}.load(std::memory_order_seq_cst) & 1) == 0;
}
}

BackgroundJob::BackgroundJob() {
    availability = std::make_unique<Semaphore>(1, 1);
    finished = true;
}

BackgroundJob::~BackgroundJob() = default;

void BackgroundJob::mark_queued() {
    availability->wait();
    std::atomic_ref{finished}.store(false, std::memory_order_release);
}

void BackgroundJob::mark_finished() {
    std::atomic_ref{finished}.store(true, std::memory_order_release);
    availability->post();
}

void BackgroundJob::wait_until_finished() {
    availability->wait();
    availability->post();
}

IntrusivePointer<BackgroundJob> make_function_background_job(std::function<void()> const& function) {
    return IntrusivePointer<BackgroundJob>{new FuncBackgroundJob(function)};
}

void BackgroundJobRunnable::run() {
    auto& queue = background_job_queues()[static_cast<std::size_t>(queue_index)];
    queue.available->wait();
    if (background_jobs_stopped()) {
        return;
    }
    for (;;) {
        queue.lock.lock();
        IntrusivePointer<BackgroundJob> job;
        if (queue.jobs.empty()) {
            queue.lock.unlock();
        } else {
            job = std::move(queue.jobs.front());
            queue.jobs.erase(queue.jobs.begin());
            queue.lock.unlock();
        }
        if (job != nullptr) {
            job->run();
            job->mark_finished();
            job.reset();
        }
        add_load(static_cast<std::size_t>(queue_index), -1);
        std::atomic_ref{pending_background_jobs()}.fetch_add(-1, std::memory_order_acq_rel);
        queue.available->wait();
        if (background_jobs_stopped()) {
            return;
        }
    }
}

void BackgroundJob::enqueue(BackgroundJobPriority priority) {
    std::atomic_ref{pending_background_jobs()}.fetch_add(1, std::memory_order_acq_rel);
    auto queued = IntrusivePointer<BackgroundJob>::retained(this);
    mark_queued();
    auto& queue = background_job_queues()[choose_queue(priority)];
    queue.lock.lock();
    queue.jobs.push_back(std::move(queued));
    queue.lock.unlock();
    queue.available->post();
}

bool cancel_background_job(BackgroundJob* job) {
    if (job == nullptr) {
        return false;
    }
    for (auto& queue : background_job_queues()) {
        queue.lock.lock();
        for (auto& queued : queue.jobs) {
            if (queued.get() == job) {
                auto const cancelled = std::move(queued);
                queue.lock.unlock();
                return true;
            }
        }
        queue.lock.unlock();
    }
    return false;
}

void wait_for_background_jobs(std::int32_t timeout_milliseconds) {
    auto const start = System::milliseconds();
    auto& pending = pending_background_jobs();
    if (std::atomic_ref{pending}.load(std::memory_order_seq_cst) == 0) {
        return;
    }
    if (timeout_milliseconds == -1) {
        do {
            System::sleep(1);
        } while (std::atomic_ref{pending}.load(std::memory_order_seq_cst) != 0);
        return;
    }
    do {
        System::sleep(1);
        auto const elapsed = static_cast<std::uint32_t>(System::milliseconds() - start);
        if (elapsed >= static_cast<std::uint32_t>(timeout_milliseconds)) {
            return;
        }
    } while (std::atomic_ref{pending}.load(std::memory_order_seq_cst) != 0);
}

bool finish_pending_texture_jobs() {
    auto& jobs = pending_texture_jobs();
    auto finished_any = false;
    if (!jobs.empty()) {
        JobState job_state;
        auto const start = static_cast<std::uint32_t>(System::milliseconds());
        while (true) {
            auto const finished = std::find_if(jobs.begin(), jobs.end(), [](IntrusivePointer<BackgroundJob> const& job) {
                return std::atomic_ref<bool>{job->finished}.load(std::memory_order_acquire);
            });
            if (finished == jobs.end()) {
                break;
            }
            auto* const job = finished->get();
            job->wait_until_finished();
            finish_texture_load_job(job, &job_state);
            auto const position = std::ranges::find(jobs, job, &IntrusivePointer<BackgroundJob>::get);
            if (position != jobs.end()) {
                release_pending_texture_job_at(static_cast<std::size_t>(position - jobs.begin()));
            }
            finished_any = true;
            if (static_cast<std::uint32_t>(System::milliseconds()) - start >= 5) {
                break;
            }
        }
    }
    prune_expired_weak_references(true);
    return finished_any;
}

void start_background_jobs() {
    auto& queues = background_job_queues();
    for (std::size_t index = 0; index < queues.size(); ++index) {
        auto& queue = queues[index];
        queue.available = std::make_unique<Semaphore>(INT32_MAX, 0);
        queue.jobs.clear();
        std::atomic_ref{background_queue_loads()[index]}.store(0, std::memory_order_release);
    }
    std::atomic_ref{background_jobs_running()}.store(1, std::memory_order_release);
    std::atomic_ref{pending_background_jobs()}.store(0, std::memory_order_release);
    std::array<IntrusivePointer<BackgroundJobRunnable>, 3> runnables;
    for (std::size_t index = 0; index < runnables.size(); ++index) {
        runnables[index].reset(new BackgroundJobRunnable(static_cast<std::int32_t>(index)));
    }
    auto& threads = background_job_threads;
    auto thread_index = std::size_t{0};
    for (auto const& group : BACKGROUND_THREAD_GROUPS) {
        for (std::size_t member = 0; member < group.count; ++member) {
            threads[thread_index] = std::make_unique<Thread>(runnables[group.queue].get());
            auto* const thread = threads[thread_index++].get();
            thread->set_priority(group.priority);
            thread->start();
        }
    }
}

void stop_background_jobs() {
    std::atomic_ref{background_jobs_running()}.store(0, std::memory_order_release);
    auto& threads = background_job_threads;
    auto& queues = background_job_queues();
    for (auto const& thread : threads) {
        if (thread == nullptr) {
            continue;
        }
        auto* runnable = dynamic_cast<BackgroundJobRunnable*>(thread->runnable.get());
        ASSERT(runnable != nullptr);
        queues[static_cast<std::size_t>(runnable->queue_index)].available->post();
    }
    for (auto& thread : threads) {
        if (thread == nullptr) {
            continue;
        }
        thread->join();
        thread.reset();
    }
    for (auto& queue : queues) {
        queue.available.reset();
        queue.jobs.clear();
    }
}

std::array<BackgroundJobQueue, 3>& background_job_queues() {
    static std::array<BackgroundJobQueue, 3> queues;
    return queues;
}

std::uint8_t& background_jobs_running() {
    static std::uint8_t running = 0;
    return running;
}

std::int32_t& pending_background_jobs() {
    static std::int32_t pending = 0;
    return pending;
}

std::array<std::int32_t, 3>& background_queue_loads() {
    static std::array<std::int32_t, 3> loads = {};
    return loads;
}

std::vector<IntrusivePointer<BackgroundJob>>& pending_texture_jobs() {
    static std::vector<IntrusivePointer<BackgroundJob>> jobs;
    return jobs;
}

void finish_background_jobs(engine::JobState& job, bool cancel) {
    auto& jobs = engine::pending_texture_jobs();
    if (cancel && !jobs.empty()) {
        for (auto index = jobs.size(); index != 0; --index) {
            if (engine::cancel_background_job(jobs[index - 1].get())) {
                engine::release_pending_texture_job_at(index - 1);
            }
        }
    }
    while (!jobs.empty()) {
        auto* const pending_job = jobs.front().get();
        pending_job->wait_until_finished();
        if (!cancel) {
            engine::finish_texture_load_job(pending_job, &job);
        }
        auto const position = std::ranges::find(jobs, pending_job, &engine::IntrusivePointer<engine::BackgroundJob>::get);
        if (position != jobs.end()) {
            engine::release_pending_texture_job_at(static_cast<std::size_t>(position - jobs.begin()));
        }
    }
}
}
