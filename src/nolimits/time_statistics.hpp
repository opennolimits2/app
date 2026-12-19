#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {

struct TimeStatistic {
    std::uint64_t peak_milliseconds = 0;
    std::uint64_t frame_milliseconds = 0;
    std::uint64_t interval_milliseconds = 0;
    double average_milliseconds = 0;
};

struct TimeStatistics {
    std::uint32_t interval_start_milliseconds = 0;
    std::uint32_t report_start_milliseconds = 0;
    std::uint32_t report_elapsed_milliseconds = 0;
    std::uint32_t frame_count = 0;
    std::array<TimeStatistic, 15> statistics{};
    std::array<std::uint32_t, 10> frame_timestamps{};
    std::int32_t frame_timestamp_index = 0;
    std::int32_t frame_timestamp_count = 0;
    std::uint32_t script_profiling_update_milliseconds = 0;
    float frame_limit_sleep_milliseconds = 0;

    bool limit_frame_rate(std::int32_t frames_per_second);
    void reset();
    void update(std::uint64_t milliseconds, std::int32_t interval);
    void accumulate(std::int32_t index, std::uint64_t milliseconds);
    void clear_peaks();
    void set_frame(std::int32_t index, std::uint64_t milliseconds);
    std::uint64_t peak(std::int32_t index);
    double average_milliseconds_at(std::int32_t index) const;
    void average(std::uint32_t divisor);
    static TimeStatistics* instance();
};

}
