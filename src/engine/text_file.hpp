#pragma once

#include <cstddef>

namespace engine {

struct File;
struct FilePath;
struct JobState;

bool write_text_file(JobState& job, FilePath const& path, char const* text);
bool read_file_text(File* file, char* buffer, std::size_t capacity, std::size_t* length, bool skip_carriage_returns);

}
