#include "engine/parallel_worker_thread.hpp"

#include "engine/last_error.hpp"
#include "engine/parallel.hpp"
#include "engine/parallel_completion.hpp"
#include "engine/parallel_dispatch.hpp"
#include "engine/scalar_math.hpp"
#include "engine/system.hpp"

#include <atomic>
#include <functional>

namespace engine {
ParallelWorkerThread::ParallelWorkerThread() {
    completion.pending = 0;
    active_completion = nullptr;
    slot = {.index = 0, .count = -1};
    work = ParallelWork::stop;
    std::function<void()> const function = std::bind(&ParallelWorkerThread::run, this);
    thread.set_function(function);
}

ParallelWorkerThread::~ParallelWorkerThread() {
    work = ParallelWork::stop;
    slot.count = 0;
    wake.signal();
    thread.join();
}

void ParallelWorkerThread::run() {
    auto* context = System::current_last_error();
    for (;;) {
        wake.wait();
        context->parallel_slot = slot;
        switch (work) {
        case ParallelWork::indices:
            dispatch->run_indices(*index_body);
            break;
        case ParallelWork::chunks:
            dispatch->run_chunks(*range_body);
            break;
        case ParallelWork::ranges: {
            auto const* body = range_body;
            auto const assigned_range = range;
            (*body)(assigned_range.begin, assigned_range.end);
            break;
        }
        default:
            return;
        }
        auto* finished = std::atomic_ref{active_completion}.load(std::memory_order_seq_cst);
        std::atomic_ref{active_completion}.store(nullptr, std::memory_order_relaxed);
        finished->arrive();
    }
}
}
