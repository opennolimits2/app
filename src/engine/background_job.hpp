#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "engine/runnable.hpp"
#include "engine/semaphore.hpp"
#include "engine/spin_lock.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

namespace engine {

struct Thread;

enum class BackgroundJobPriority : std::int32_t {
    relaxed = 0,
    normal = 1,
    urgent = 2,
};

struct BackgroundJob : Runnable {
    std::unique_ptr<Semaphore> availability;
    bool finished = false;

    BackgroundJob();
    ~BackgroundJob() override;
    void mark_queued();
    void mark_finished();
    void wait_until_finished();
    void enqueue(BackgroundJobPriority priority);
};

struct BackgroundJobQueue {
    SpinLock lock;
    std::unique_ptr<Semaphore> available;
    std::vector<IntrusivePointer<BackgroundJob>> jobs;
};

IntrusivePointer<BackgroundJob> make_function_background_job(std::function<void()> const& function);

std::uint8_t& background_jobs_running();
std::int32_t& pending_background_jobs();
std::array<std::int32_t, 3>& background_queue_loads();
std::array<BackgroundJobQueue, 3>& background_job_queues();

bool finish_pending_texture_jobs();
std::vector<IntrusivePointer<BackgroundJob>>& pending_texture_jobs();
struct JobState;

void finish_texture_load_job(BackgroundJob* job, JobState* job_state);
void release_pending_texture_job_at(std::size_t index);
void finish_background_jobs(JobState& job, bool cancel);

void start_background_jobs();
void stop_background_jobs();

bool cancel_background_job(BackgroundJob* job);
void wait_for_background_jobs(std::int32_t timeout_milliseconds);

}
