#pragma once

#include "engine/log_function.hpp"
#include "engine/temp_c_string.hpp"

#include <cstdint>

namespace nolimits {
struct ProfilingTimer {
    ProfilingTimer(char const* timer_name, std::int32_t start);
    ProfilingTimer(ProfilingTimer const&) = delete;
    ProfilingTimer& operator=(ProfilingTimer const&) = delete;
    ~ProfilingTimer();

    std::uint64_t start_nanoseconds = 0;
    engine::TempCString<128> name;
    engine::LogLevel level = engine::LogLevel::notice;
    bool running = false;
    bool reports_nanoseconds = false;
};
}
