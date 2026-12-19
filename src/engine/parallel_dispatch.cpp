#include "engine/parallel_dispatch.hpp"

#include "engine/parallel.hpp"
#include "engine/parallel_completion.hpp"
#include "engine/parallel_worker_thread.hpp"
#include "engine/scalar_math.hpp"
#include "engine/spin_lock.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace engine {
void ParallelDispatch::release_workers(std::int32_t assigned) const {
    auto& lock = parallel_workers_lock();
    lock.lock();
    for (auto index = 0; index < assigned; ++index) {
        auto* worker = workers[static_cast<std::size_t>(index)];
        worker->slot.index = 0;
        std::atomic_ref{worker->active_completion}.store(nullptr, std::memory_order_release);
    }
    lock.unlock();
}

void ParallelDispatch::run_chunks(ParallelRangeBody const& body) {
    for (;;) {
        auto first = 0;
        auto last = 0;
        if (single_atomic) {
            first = std::atomic_ref{next_atomic}.fetch_add(1, std::memory_order_acq_rel);
            if (first >= end) {
                return;
            }
            last = first + 1;
        } else {
            auto const range_end = end;
            auto const chunk_size = chunk;
            if (chunks_atomic) {
                first = std::atomic_ref{next_atomic}.fetch_add(chunk_size, std::memory_order_acq_rel);
                if (first >= range_end) {
                    return;
                }
                auto const chunk_end = wrapped_sum(first, chunk_size);
                last = chunk_end < range_end ? chunk_end : range_end;
            } else {
                auto& lock = parallel_dispatch_lock();
                lock.lock();
                first = next_locked;
                auto const remaining = wrapped_difference(range_end, first);
                auto const taken = chunk_size < remaining ? chunk_size : remaining;
                last = wrapped_sum(taken, first);
                next_locked = last;
                lock.unlock();
                if (taken == 0) {
                    return;
                }
            }
        }
        body(first, last);
    }
}

void ParallelDispatch::run_indices(ParallelIndexBody const& body) {
    for (;;) {
        auto index = 0;
        if (single_atomic) {
            index = std::atomic_ref{next_atomic}.fetch_add(1, std::memory_order_acq_rel);
            if (index >= end) {
                return;
            }
        } else {
            auto const range_end = end;
            auto& lock = parallel_dispatch_lock();
            lock.lock();
            index = next_locked;
            if (index >= range_end) {
                lock.unlock();
                return;
            }
            next_locked = index + 1;
            lock.unlock();
        }
        body(index);
    }
}
}
