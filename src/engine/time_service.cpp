#include "engine/time_service.hpp"

#include "engine/allege.hpp"
#include "engine/system.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace engine {
namespace {
constexpr auto WRAPPED_TIME_PERIOD = 8192.0f;
constexpr auto MILLISECONDS_TO_SECONDS = 0.001;
constexpr auto SAMPLE_RING_SIZE = 16;
constexpr auto MAXIMUM_SLEEP_MILLISECONDS = 1000u;
}

TimeService::TimeService() {
    auto weight = 1.0;
    for (auto& sample_weight : sample_weights) {
        sample_weight = weight;
        weight *= 0.9;
    }
    reset();
}

void TimeService::reset() {
    wrapped_time = 0;
    step_duration = 0;
    real_step_duration = 0;
    time_factor = 1;
    current_time = 0;
    frame_duration = 0;
    frame_start_time = 0;
    frame_end_time = 0;
    maximum_frame_duration = std::numeric_limits<float>::max();
    frame_start_wrapped_time = 0;
    frame_end_wrapped_time = 0;
    sample_count = 0;
    sample_index = 0;
    last_clock_milliseconds = 0;
    maximum_sample_milliseconds = std::numeric_limits<std::uint32_t>::max();
    mode = TimeServiceMode::stopped;
    paused = false;
    poster_rendering = false;
    in_sub_step = false;
}

void TimeService::reset_samples() {
    sample_count = 0;
    sample_index = 0;
}

void TimeService::set_maximum_frame_duration(double duration) {
    maximum_frame_duration = std::max(duration, 0.001);
}

void TimeService::set_sub_step(std::int32_t index, std::int32_t count) {
    ASSERT(count > 0);
    ASSERT(index >= 0 && index < count);
    auto fraction = 1.0 / static_cast<double>(count);
    auto wrapped = frame_start_wrapped_time;
    if (paused || mode != TimeServiceMode::running) {
        current_time = frame_start_time;
    } else if (index == count - 1) {
        current_time = frame_end_time;
        wrapped = frame_end_wrapped_time;
    } else {
        auto elapsed = frame_duration * (fraction * static_cast<double>(index + 1) * static_cast<double>(time_factor));
        current_time = frame_start_time + elapsed;
        wrapped = static_cast<float>(elapsed + static_cast<double>(frame_start_wrapped_time));
        while (wrapped >= WRAPPED_TIME_PERIOD) {
            wrapped = wrapped + -WRAPPED_TIME_PERIOD;
        }
    }
    wrapped_time = wrapped;
    auto real_step = fraction * frame_duration;
    real_step_duration = static_cast<float>(real_step);
    step_duration = static_cast<float>(real_step * static_cast<double>(time_factor));
}

void TimeService::update(double delta, bool advance, bool fixed_step, bool measure) {
    auto const previous_clock = last_clock_milliseconds;
    auto now = static_cast<std::uint32_t>(System::milliseconds());
    last_clock_milliseconds = now;
    auto duration = delta;
    if (advance) {
        frame_start_time = frame_end_time;
        frame_start_wrapped_time = frame_end_wrapped_time;
        if (!fixed_step) {
            sample_count = 0;
            sample_index = 0;
        } else if (sample_count == 0) {
            clock_samples[0] = now;
            clock_samples[1] = now;
            sample_count = 1;
            sample_index = 1;
        } else {
            auto const previous_sample = clock_samples[1];
            clock_samples[0] = previous_sample;
            clock_samples[1] = now;
            sample_count = 2;
            sample_index = 2;
            auto const elapsed = now - previous_sample;
            auto const interval = maximum_sample_milliseconds < elapsed ? maximum_sample_milliseconds : elapsed;
            auto weight_sum = 0.0;
            auto weighted_sum = 0.0;
            weight_sum += sample_weights[0];
            weighted_sum += sample_weights[0] * static_cast<double>(interval);
            auto expected = weighted_sum / weight_sum;
            expected = expected * -0.001;
            expected = delta + expected;
            expected = expected * 1000.0;
            expected = expected + (!(expected >= 0.0) ? -0x1.ffffffffffffcp-2 : 0.5);
            auto const wait = static_cast<std::int32_t>(expected);
            if (wait >= 1) {
                System::sleep(static_cast<std::uint32_t>(wait) < MAXIMUM_SLEEP_MILLISECONDS ? static_cast<std::uint32_t>(wait) : MAXIMUM_SLEEP_MILLISECONDS);
                now = static_cast<std::uint32_t>(System::milliseconds());
                last_clock_milliseconds = now;
                clock_samples[1] = now;
            }
        }
        frame_duration = duration;
    } else {
        if (sample_count >= 1 && previous_clock == now) {
            do {
                System::sleep(1);
                now = static_cast<std::uint32_t>(System::milliseconds());
                last_clock_milliseconds = now;
            } while (previous_clock == now);
        }
        frame_start_time = frame_end_time;
        frame_start_wrapped_time = frame_end_wrapped_time;
        auto const slot = sample_index;
        sample_index = slot + 1;
        clock_samples[static_cast<std::size_t>(slot)] = now;
        if (sample_index == SAMPLE_RING_SIZE) {
            sample_index = 0;
        }
        if (sample_count <= 15) {
            sample_count = sample_count + 1;
        }
        duration = 0.0;
        if (measure) {
            if (sample_count >= 2) {
                auto index = (sample_index + 15) % SAMPLE_RING_SIZE;
                auto weight_sum = 0.0;
                auto weighted_sum = 0.0;
                for (auto remaining = sample_count - 1, weight_index = 0; remaining != 0; --remaining, ++weight_index) {
                    auto const next = (index - 1) & 0xf;
                    auto const elapsed = clock_samples[static_cast<std::size_t>(index)] - clock_samples[static_cast<std::size_t>(next)];
                    auto const interval = maximum_sample_milliseconds < elapsed ? maximum_sample_milliseconds : elapsed;
                    auto const weight = sample_weights[static_cast<std::size_t>(weight_index)];
                    weight_sum += weight;
                    weighted_sum += weight * static_cast<double>(interval);
                    index = next;
                }
                duration = weighted_sum / weight_sum * MILLISECONDS_TO_SECONDS;
            }
        } else if (sample_count >= 2) {
            auto const previous = sample_index + (sample_index < 1 ? 15 : -1);
            auto const earlier = previous + (previous < 1 ? 15 : -1);
            auto const elapsed = clock_samples[static_cast<std::size_t>(previous)] - clock_samples[static_cast<std::size_t>(earlier)];
            auto const interval = maximum_sample_milliseconds < elapsed ? maximum_sample_milliseconds : elapsed;
            duration = static_cast<double>(interval) * MILLISECONDS_TO_SECONDS;
        }
        frame_duration = duration;
        if (maximum_frame_duration < static_cast<double>(std::numeric_limits<float>::max())) {
            auto const limited = maximum_frame_duration / static_cast<double>(time_factor);
            duration = limited < duration ? limited : duration;
            frame_duration = duration;
        }
    }
    auto const elapsed_time = duration * static_cast<double>(time_factor);
    double current;
    float wrapped;
    if (paused == 0 && mode == TimeServiceMode::running) {
        frame_end_time = elapsed_time + frame_start_time;
        wrapped = static_cast<float>(elapsed_time + static_cast<double>(frame_start_wrapped_time));
        while (wrapped >= WRAPPED_TIME_PERIOD) {
            wrapped = wrapped + -WRAPPED_TIME_PERIOD;
        }
        frame_end_wrapped_time = wrapped;
        current = frame_end_time;
    } else {
        frame_end_time = frame_start_time;
        wrapped = frame_start_wrapped_time;
        frame_end_wrapped_time = wrapped;
        current = frame_start_time;
    }
    current_time = current;
    wrapped_time = wrapped;
    real_step_duration = static_cast<float>(duration);
    step_duration = static_cast<float>(elapsed_time);
}

float TimeService::wrap_time(double time, double delta) {
    return static_cast<float>(std::fmod(time + delta, 8192.0));
}
}
