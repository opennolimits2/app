#include "engine/parallel.hpp"

#include "engine/last_error.hpp"
#include "engine/parallel_completion.hpp"
#include "engine/parallel_dispatch.hpp"
#include "engine/parallel_options.hpp"
#include "engine/parallel_worker_thread.hpp"
#include "engine/scalar_math.hpp"
#include "engine/spin_lock.hpp"
#include "engine/system.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine {
namespace {
std::unique_ptr<ParallelWorkerThread[]> parallel_workers;
constexpr auto ATOMIC_INDEX_LIMIT = 0x7ffffffe;

}

template <typename Work>
void ParallelThreadSlot::run(Work const& work) const {
    auto* context = System::current_last_error();
    auto const saved = context->parallel_slot;
    context->parallel_slot = *this;
    work();
    context->parallel_slot = saved;
}

std::int32_t ParallelDispatch::assign_workers(std::int32_t wanted, ThreadPriority priority) {
    auto& lock = parallel_workers_lock();
    lock.lock();
    auto assigned = 0;
    ParallelCompletion* first_completion = nullptr;
    for (auto index = 0; index < parallel_worker_count && assigned < wanted; ++index) {
        auto* worker = &parallel_workers[index];
        if (worker->slot.index != 0) {
            continue;
        }
        workers[static_cast<std::size_t>(assigned)] = worker;
        if (first_completion == nullptr) {
            first_completion = &worker->completion;
        }
        worker->slot.index = assigned + 1;
        std::atomic_ref{worker->active_completion}.store(first_completion, std::memory_order_release);
        if (worker->thread.priority != priority) {
            worker->thread.set_priority(priority);
        }
        ++assigned;
    }
    lock.unlock();
    completion = first_completion;
    return assigned;
}

void start_parallel_workers(std::int32_t thread_count, ThreadPriority priority) {
    std::atomic_ref{parallel_priority()}.store(priority, std::memory_order_release);
    auto const limited = thread_count < 16 ? thread_count : 16;
    auto const helpers = (limited > 1 ? limited : 1) - 1;
    auto& count = parallel_worker_count;
    if (count == helpers) {
        return;
    }
    auto& workers = parallel_workers;
    workers.reset();
    count = helpers;
    if (helpers == 0) {
        return;
    }
    auto const element_count = static_cast<std::size_t>(static_cast<std::uint32_t>(helpers));
    workers = std::make_unique<ParallelWorkerThread[]>(element_count);
    for (auto index = 0; index < count; ++index) {
        auto& worker_thread = parallel_workers[index].thread;
        worker_thread.set_priority(priority);
        worker_thread.start();
    }
}

void stop_parallel_workers() {
    parallel_workers.reset();
    parallel_worker_count = 0;
}

void set_parallel_priority(ThreadPriority priority) {
    std::atomic_ref{parallel_priority()}.store(priority, std::memory_order_relaxed);
    std::atomic_thread_fence(std::memory_order_seq_cst);
}

void ParallelOptions::parallel_for(std::int32_t begin, std::int32_t end, ParallelRangeBody const& body) const {
    auto const length = wrapped_difference(end, begin);
    if (length < 2) {
        if (length == 1) {
            ParallelThreadSlot{.index = 0, .count = 1}.run([&] { body(begin, end); });
        }
        return;
    }
    auto const limit = helper_limit();
    auto const share_count = static_cast<std::uint32_t>(length - 1);
    auto const wanted = share_count < limit ? share_count : limit;
    auto const helpers = clamped_helpers(wanted);
    ParallelDispatch dispatch;
    auto assigned = 0;
    auto dispatched = 0;
    auto thread_count = 1;
    auto workers_assigned = false;
    auto current = begin;
    if (parallel_worker_count != 0 && wanted != 0) {
        assigned = dispatch.assign_workers(helpers, priority);
        if (assigned != 0) {
            dispatch.completion->expect(assigned);
            thread_count = assigned + 1;
            workers_assigned = true;
            for (auto remaining = assigned; remaining != 0; --remaining) {
                auto const share = wrapped_difference(end, current) / (remaining + 1);
                auto const share_end = wrapped_sum(share != 0 ? share : 1, current);
                if (!(share_end < end) || current >= share_end) {
                    break;
                }
                auto& worker = *dispatch.workers[static_cast<std::size_t>(dispatched)];
                worker.slot.count = thread_count;
                worker.work = ParallelWork::ranges;
                worker.range_body = &body;
                worker.range = {.begin = current, .end = share_end};
                worker.wake.signal();
                ++dispatched;
                current = share_end;
            }
        }
    }
    if (current < end) {
        ParallelThreadSlot{.index = 0, .count = thread_count}.run([&] { body(current, end); });
    }
    if (dispatched != 0) {
        auto* completion = dispatch.completion;
        auto const undispatched = assigned - dispatched;
        if (undispatched >= 1) {
            std::atomic_ref{completion->pending}.fetch_add(-undispatched, std::memory_order_acq_rel);
        }
        completion->arrive_and_wait();
    }
    auto& lock = parallel_workers_lock();
    lock.lock();
    if (workers_assigned) {
        for (auto index = 0; index < assigned; ++index) {
            auto* worker = dispatch.workers[static_cast<std::size_t>(index)];
            worker->slot.index = 0;
            std::atomic_ref{worker->active_completion}.store(nullptr, std::memory_order_release);
        }
    }
    lock.unlock();
}

void ParallelOptions::parallel_for_chunked(std::int32_t begin, std::int32_t end, std::int32_t chunk, ParallelRangeBody const& body) const {
    auto const length = wrapped_difference(end, begin);
    auto const chunk_size = chunk > 1 ? chunk : 1;
    if (length < 1) {
        return;
    }
    auto const run_alone = [&] { ParallelThreadSlot{.index = 0, .count = 1}.run([&] { body(begin, end); }); };
    if (static_cast<std::uint32_t>(length) <= static_cast<std::uint32_t>(chunk_size)) {
        run_alone();
        return;
    }
    auto const limit = helper_limit();
    auto const shares = static_cast<std::uint32_t>(length - 1);
    auto const share_count = static_cast<std::uint32_t>(chunk_size) < 2 ? shares : shares / static_cast<std::uint32_t>(chunk_size);
    auto const wanted = share_count < limit ? share_count : limit;
    auto const helpers = clamped_helpers(wanted);
    auto const pool = parallel_worker_count;
    if (wanted == 0 || pool == 0) {
        run_alone();
        return;
    }
    ParallelDispatch dispatch;
    auto const assigned = dispatch.assign_workers(helpers, priority);
    if (assigned == 0) {
        run_alone();
        return;
    }
    dispatch.completion->expect(assigned);
    dispatch.end = end;
    dispatch.chunk = chunk_size;
    if (end > begin && chunk <= 1) {
        dispatch.single_atomic = ATOMIC_INDEX_LIMIT - assigned > end;
    }
    if (dispatch.single_atomic) {
        std::atomic_ref{dispatch.next_atomic}.store(begin, std::memory_order_release);
    } else {
        if (end > begin) {
            auto reach = end;
            auto overflows = false;
            for (auto additions = assigned + 1; additions != 0; --additions) {
                reach = wrapped_sum(reach, chunk_size);
                if (reach <= end) {
                    overflows = true;
                    break;
                }
            }
            if (!overflows) {
                dispatch.chunks_atomic = true;
                std::atomic_ref{dispatch.next_atomic}.store(begin, std::memory_order_release);
            }
        }
        if (!dispatch.chunks_atomic) {
            dispatch.next_locked = begin;
        }
    }
    auto const thread_count = assigned + 1;
    for (auto index = 0; index < assigned; ++index) {
        auto& worker = *dispatch.workers[static_cast<std::size_t>(index)];
        worker.slot.count = thread_count;
        worker.work = ParallelWork::chunks;
        worker.range_body = &body;
        worker.dispatch = &dispatch;
        worker.wake.signal();
    }
    ParallelThreadSlot{.index = 0, .count = thread_count}.run([&] { dispatch.run_chunks(body); });
    dispatch.completion->arrive_and_wait();
    dispatch.release_workers(assigned);
}

void ParallelOptions::run_each_index(std::int32_t begin, std::int32_t end, ParallelIndexBody const& body) {
    ParallelThreadSlot{.index = 0, .count = 1}.run([&] {
        for (auto index = begin; index < end; ++index) {
            body(index);
        }
    });
}

void ParallelOptions::parallel_for_each(std::int32_t begin, std::int32_t end, ParallelIndexBody const& body) const {
    auto const length = wrapped_difference(end, begin);
    if (length < 1) {
        return;
    }
    if (length == 1) {
        run_each_index(begin, end, body);
        return;
    }
    auto const limit = helper_limit();
    auto const share_count = static_cast<std::uint32_t>(length - 1);
    auto const wanted = share_count < limit ? share_count : limit;
    auto const helpers = clamped_helpers(wanted);
    if (parallel_worker_count == 0 || wanted == 0) {
        run_each_index(begin, end, body);
        return;
    }
    ParallelDispatch dispatch;
    auto const assigned = dispatch.assign_workers(helpers, priority);
    if (assigned == 0) {
        run_each_index(begin, end, body);
        return;
    }
    dispatch.completion->expect(assigned);
    dispatch.end = end;
    dispatch.chunk = 1;
    dispatch.chunks_atomic = false;
    dispatch.single_atomic = end > begin && ATOMIC_INDEX_LIMIT - assigned > end;
    if (dispatch.single_atomic) {
        std::atomic_ref{dispatch.next_atomic}.store(begin, std::memory_order_release);
    } else {
        dispatch.next_locked = begin;
    }
    auto const thread_count = assigned + 1;
    for (auto index = 0; index < assigned; ++index) {
        auto& worker = *dispatch.workers[static_cast<std::size_t>(index)];
        worker.slot.count = thread_count;
        worker.work = ParallelWork::indices;
        worker.index_body = &body;
        worker.dispatch = &dispatch;
        worker.wake.signal();
    }
    ParallelThreadSlot{.index = 0, .count = thread_count}.run([&] { dispatch.run_indices(body); });
    dispatch.completion->arrive_and_wait();
    dispatch.release_workers(assigned);
}

std::int32_t parallel_thread_index() {
    return System::current_last_error()->parallel_slot.index;
}

SpinLock& parallel_workers_lock() {
    static SpinLock lock;
    return lock;
}

SpinLock& parallel_dispatch_lock() {
    static SpinLock lock;
    return lock;
}

ThreadPriority& parallel_priority() {
    static ThreadPriority priority = ThreadPriority::normal;
    return priority;
}
}
