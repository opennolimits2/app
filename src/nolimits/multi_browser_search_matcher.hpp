#pragma once

#include "engine/file_path.hpp"

#include <string>
#include <vector>

namespace engine::gui {
struct FileFilter;
}

namespace nolimits {
struct MultiBrowserEntryDescription;

struct MultiBrowserSearchMatcher {
    std::vector<std::string> entry_words;
    std::vector<std::string> candidate_words;
    std::string text;
    engine::FilePath path;

    float score(MultiBrowserEntryDescription const& description, std::vector<std::string> const& query_words, engine::gui::FileFilter const* file_filter);
    static void split_words(std::string& source, std::vector<std::string>& words);

private:
    void add_unique_words();
};
}
