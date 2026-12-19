#pragma once

#include "engine/file_path.hpp"
#include "engine/job_state.hpp"

namespace engine {

bool create_directory_recursive(JobState& job, FilePath const& path);

}
