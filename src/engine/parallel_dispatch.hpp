#pragma once

#include "engine/parallel.hpp"
#include "engine/parallel_completion.hpp"
#include "engine/thread.hpp"

#include <array>
#include <cstdint>
#include <functional>

namespace engine {
struct ParallelWorkerThread;

struct ParallelDispatch {
    std::array<ParallelWorkerThread*, 15> workers = {};
    ParallelCompletion* completion = nullptr;
    std::int32_t next_atomic = 0;
    std::int32_t next_locked = 0;
    std::int32_t end = 0;
    std::int32_t chunk = 0;
    bool single_atomic = false;
    bool chunks_atomic = false;

    std::int32_t assign_workers(std::int32_t wanted, ThreadPriority priority);
    void release_workers(std::int32_t assigned) const;
    void run_chunks(ParallelRangeBody const& body);
    void run_indices(ParallelIndexBody const& body);
};
}
