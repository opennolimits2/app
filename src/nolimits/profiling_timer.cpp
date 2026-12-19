#include "nolimits/profiling_timer.hpp"

#include "engine/log_function.hpp"
#include "engine/system.hpp"
#include "nolimits/main.hpp"

#include <cinttypes>
#include <cstdint>
#include <cstring>
#include <new>

namespace nolimits {

ProfilingTimer::ProfilingTimer(char const* timer_name, std::int32_t start) {
    if (timer_name != nullptr) {
        name.append(timer_name);
    }
    if (start != 0) {
        running = true;
        start_nanoseconds = engine::System::profiling_clock_nanoseconds();
    }
}

ProfilingTimer::~ProfilingTimer() {
    if (running) {
        auto elapsed = engine::System::profiling_clock_nanoseconds() - start_nanoseconds;
        if (!reports_nanoseconds) {
            elapsed = engine::System::nanoseconds_to_microseconds(elapsed);
        }
        running = false;
        char const* timer_name = nullptr;
        if (name.length != 0) {
            timer_name = name.text;
        }
        if (timer_name == nullptr) {
            timer_name = "Time needed";
        }
        engine::log_leveled(level, !reports_nanoseconds ? ("%s: %" PRIu64 "us\n") : ("%s: %" PRIu64 "ns\n"), timer_name, elapsed);
    }
}

}
