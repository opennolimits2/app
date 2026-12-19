#pragma once

#include <cstdint>
#include <vector>

namespace engine {

struct FilePath;
struct JobState;

bool load_binary_file(JobState& job, FilePath const& path, std::vector<std::uint8_t>& bytes);


}
