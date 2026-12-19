#pragma once

#include "engine/job_state.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine {
struct JobProgressStep;

enum class JobStatusStyle : std::uint8_t {
    plain = 0,
    cancellable = 1,
    compact = 2,
    compact_lowered = 3,
};

struct JobProgressStepContent {
    JobState* job = nullptr;
    JobProgressStep* child = nullptr;
    double progress = 0;
    double child_scale = 0;
    double reserved = 0;
    double scale = 0;
    std::uint64_t total_count = 0;
    std::string text;
};

struct JobProgressStep {
    JobProgressStepContent step_content;

    JobProgressStep(JobState* job, std::uint64_t total_count);
    JobProgressStep(JobProgressStep const&) = delete;
    JobProgressStep& operator=(JobProgressStep const&) = delete;
    ~JobProgressStep();

    JobProgressStepContent& content();
    void set(std::uint64_t count, char const* text);
    void update(std::uint64_t count, char const* text);

private:
    void pop(JobState* job);
};

void pump_job_progress(JobState* job, bool forced);
void set_job_status(JobState& job, char const* text, JobStatusStyle style);
void show_job_messages(JobState* job, std::int32_t level);
}
