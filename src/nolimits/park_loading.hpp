#pragma once

#include "engine/file_path.hpp"
#include "engine/job_state.hpp"
#include "nolimits/park.hpp"

namespace nolimits {
void report_park_content(engine::JobState& job, Park* park);
void update_park_start_view(Park* park);
}
