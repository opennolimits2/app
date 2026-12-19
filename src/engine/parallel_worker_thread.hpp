#pragma once

#include "engine/event.hpp"
#include "engine/parallel.hpp"
#include "engine/parallel_completion.hpp"
#include "engine/parallel_dispatch.hpp"
#include "engine/parallel_thread_slot.hpp"
#include "engine/thread.hpp"

#include <functional>

namespace engine {
struct ParallelWorkerThread {
    Event wake;
    ParallelCompletion completion;
    ParallelCompletion* active_completion = nullptr;
    ParallelThreadSlot slot;
    ParallelWork work = ParallelWork::stop;
    ParallelRangeBody const* range_body = nullptr;
    ParallelIndexBody const* index_body = nullptr;
    ParallelRange range = {};
    ParallelDispatch* dispatch = nullptr;
    Thread thread;

    ParallelWorkerThread();
    ~ParallelWorkerThread();
    void run();
};
}
