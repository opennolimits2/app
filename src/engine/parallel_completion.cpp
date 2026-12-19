#include "engine/parallel_completion.hpp"

#include "engine/scalar_math.hpp"

#include <atomic>
#include <cstdint>

namespace engine {
void ParallelCompletion::expect(std::int32_t arrivals) noexcept {
    std::atomic_ref{pending}.store(arrivals, std::memory_order_release);
}

void ParallelCompletion::arrive() noexcept {
    if (std::atomic_ref{pending}.fetch_add(-1, std::memory_order_acq_rel) > 0) {
        return;
    }
    event.signal();
}

void ParallelCompletion::arrive_and_wait() noexcept {
    if (std::atomic_ref{pending}.fetch_add(-1, std::memory_order_acq_rel) < 1) {
        return;
    }
    event.wait();
}
}
