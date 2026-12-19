#include "nolimits/time_statistics.hpp"

#include "engine/runtime_exception.hpp"
#include "nolimits/main_application.hpp"

#include <cstdint>

namespace nolimits {
void TimeStatistics::reset() {
    for (auto& statistic : statistics) {
        if (statistic.frame_milliseconds > statistic.peak_milliseconds) {
            statistic.peak_milliseconds = statistic.frame_milliseconds;
        }
        statistic.frame_milliseconds = 0;
    }
}

void TimeStatistics::update(std::uint64_t milliseconds, std::int32_t interval) {
    auto const now = static_cast<std::uint32_t>(milliseconds);
    auto const elapsed = now - report_start_milliseconds;
    if (elapsed < static_cast<std::uint32_t>(interval)) {
        report_elapsed_milliseconds = 0;
        return;
    }
    report_start_milliseconds = now;
    report_elapsed_milliseconds = elapsed;
}

void TimeStatistics::accumulate(std::int32_t index, std::uint64_t milliseconds) {
    if (static_cast<std::uint32_t>(index) > 0xe) {
        engine::throw_runtime_exception("Invalid time stat index");
    }
    auto& statistic = statistics[static_cast<std::uint32_t>(index)];
    statistic.frame_milliseconds += milliseconds;
    statistic.interval_milliseconds += milliseconds;
}

void TimeStatistics::clear_peaks() {
    for (auto& statistic : statistics) {
        statistic.peak_milliseconds = 0;
    }
}

void TimeStatistics::set_frame(std::int32_t index, std::uint64_t milliseconds) {
    if (static_cast<std::uint32_t>(index) > 0xe) {
        return;
    }
    auto& statistic = statistics[static_cast<std::uint32_t>(index)];
    statistic.frame_milliseconds = milliseconds;
    statistic.interval_milliseconds += milliseconds;
}

std::uint64_t TimeStatistics::peak(std::int32_t index) {
    if (static_cast<std::uint32_t>(index) > 0xe) {
        return 0;
    }
    auto& statistic = statistics[static_cast<std::uint32_t>(index)];
    if (statistic.frame_milliseconds > statistic.peak_milliseconds) {
        statistic.peak_milliseconds = statistic.frame_milliseconds;
        return statistic.frame_milliseconds;
    }
    return statistic.peak_milliseconds;
}

double TimeStatistics::average_milliseconds_at(std::int32_t index) const {
    if (static_cast<std::uint32_t>(index) > 0xe) {
        return 0.0;
    }
    return statistics[static_cast<std::uint32_t>(index)].average_milliseconds;
}

void TimeStatistics::average(std::uint32_t divisor) {
    if (divisor == 0) {
        return;
    }
    auto const divisor_value = static_cast<double>(divisor);
    for (auto& statistic : statistics) {
        statistic.average_milliseconds = static_cast<double>(statistic.interval_milliseconds) / divisor_value;
        statistic.interval_milliseconds = 0;
    }
}

TimeStatistics* TimeStatistics::instance() {
    static TimeStatistics statistics;
    return &statistics;
}
}
