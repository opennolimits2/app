#pragma once

#include "engine/event.hpp"
#include "engine/parallel_thread_slot.hpp"
#include "engine/thread.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>

namespace engine {
inline constexpr std::int32_t AUTOMATIC_THREAD_COUNT = -1;
inline constexpr std::int32_t SERIAL_THREAD_COUNT = 1;

struct SpinLock;

using ParallelRangeBody = std::function<void(std::int32_t, std::int32_t)>;
using ParallelIndexBody = std::function<void(std::int32_t)>;

enum class ParallelWork : std::uint8_t {
    stop = 0,
    ranges = 1,
    chunks = 2,
    indices = 3,
};

struct ParallelRange {
    std::int32_t begin = 0;
    std::int32_t end = 0;
};

struct ParallelWorkerThread;

SpinLock& parallel_workers_lock();
SpinLock& parallel_dispatch_lock();
inline std::int32_t parallel_worker_count = 0;
ThreadPriority& parallel_priority();

void start_parallel_workers(std::int32_t thread_count, ThreadPriority priority);
void stop_parallel_workers();
void set_parallel_priority(ThreadPriority priority);
std::int32_t parallel_thread_index();

}
