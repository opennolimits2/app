#pragma once

#include "engine/file_path.hpp"
#include "engine/job_state.hpp"

namespace nolimits {

bool create_new_park(engine::JobState& job, engine::FilePath const& path);

}
