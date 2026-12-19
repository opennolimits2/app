#include "engine/thread.hpp"

#include "engine/runnable_from_functor.hpp"

#if defined(_WIN32)
#include <windows.h>
#else
#include <pthread.h>
#include <sched.h>
#endif

#include <array>
#include <cstddef>
#include <functional>
#include <thread>

namespace engine {
Thread::Thread(Runnable* runnable_object) : runnable(IntrusivePointer<Runnable>::retained(runnable_object)) {
}

Thread::~Thread() {
    if (handle.joinable()) {
        handle.detach();
    }
}

void Thread::start() {
    if (started) {
        return;
    }
    handle = std::thread(&Thread::run, this);
    started = true;
    set_priority(priority);
}

void Thread::set_priority(ThreadPriority new_priority) {
    priority = new_priority;
    if (!started) {
        return;
    }
#if defined(_WIN32)
    constexpr std::array<int, 6> windows_priorities = {THREAD_PRIORITY_LOWEST,       THREAD_PRIORITY_BELOW_NORMAL, THREAD_PRIORITY_NORMAL,
                                                       THREAD_PRIORITY_ABOVE_NORMAL, THREAD_PRIORITY_HIGHEST,      THREAD_PRIORITY_TIME_CRITICAL};
    SetThreadPriority(handle.native_handle(), windows_priorities[static_cast<std::size_t>(new_priority)]);
#else
    auto native_handle = handle.native_handle();
    auto policy = 0;
    sched_param parameters;
    pthread_getschedparam(native_handle, &policy, &parameters);
    auto maximum = sched_get_priority_max(policy);
    auto minimum = sched_get_priority_min(policy);
    auto normal = minimum + (maximum - minimum) / 2;
    normal = normal > minimum ? normal : minimum;
    normal = maximum < normal ? maximum : normal;
    auto value = normal;
    switch (new_priority) {
    case ThreadPriority::lowest:
        value = minimum;
        break;
    case ThreadPriority::low:
        value = normal - 1 > minimum ? normal - 1 : minimum;
        break;
    case ThreadPriority::normal:
        break;
    case ThreadPriority::high:
        value = maximum < normal + 1 ? maximum : normal + 1;
        break;
    case ThreadPriority::highest:
        value = maximum < normal + 2 ? maximum : normal + 2;
        break;
    case ThreadPriority::time_critical:
        value = maximum;
        break;
    }
    auto at_least_minimum = value > minimum ? value : minimum;
    parameters.sched_priority = value > maximum ? maximum : at_least_minimum;
    pthread_setschedparam(native_handle, policy, &parameters);
#endif
}

void Thread::join() {
    if (!started) {
        return;
    }
    handle.join();
    started = false;
}

Thread::Thread(std::function<void()> const& function) : runnable(new RunnableFromFunctor(function)) {
}

void Thread::set_function(std::function<void()> const& function) {
    runnable.reset(new RunnableFromFunctor(function));
}
}
