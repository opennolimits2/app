#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace engine {
struct File;
struct FilePath;
struct JobState;

struct ItemList {
    std::string list_tag;
    std::string item_tag;
    std::vector<std::string> items;

    bool load(JobState& job_state, FilePath const& path, bool ignore_missing_file);
    bool load_file(JobState& job_state, File* file);
};
}
