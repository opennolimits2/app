#pragma once

#include "engine/file_path.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace engine {

struct JobState;

void add_job_warning_formatted(JobState& job_state, char const* format, ...);

}
