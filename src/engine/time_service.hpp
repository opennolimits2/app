#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {

enum class TimeServiceMode : std::uint8_t {
    stopped = 0,
    running = 1,
    editor = 2,
};

struct TimeService {
    std::array<std::uint32_t, 16> clock_samples{};
    std::array<double, 15> sample_weights{};
    double current_time = 0;
    double frame_duration = 0;
    double frame_start_time = 0;
    double frame_end_time = 0;
    double maximum_frame_duration = 0;
    float frame_start_wrapped_time = 0;
    float frame_end_wrapped_time = 0;
    std::int32_t sample_count = 0;
    std::int32_t sample_index = 0;
    std::uint32_t last_clock_milliseconds = 0;
    std::uint32_t maximum_sample_milliseconds = 0;
    float wrapped_time = 0;
    float step_duration = 0;
    float real_step_duration = 0;
    float time_factor = 0;
    TimeServiceMode mode = TimeServiceMode::stopped;
    bool paused = false;
    bool poster_rendering = false;
    bool in_sub_step = false;

    TimeService();
    void reset();
    void reset_samples();
    void set_maximum_frame_duration(double duration);
    void set_sub_step(std::int32_t index, std::int32_t count);
    void update(double delta, bool advance, bool fixed_step, bool measure);
    static float wrap_time(double time, double delta);
};

}
