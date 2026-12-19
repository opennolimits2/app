#pragma once

#include "engine/file_path.hpp"
#include "nolimits/multi_browser.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
struct MultiBrowserSearchResultsCategory : MultiBrowserCategory {
    std::vector<MultiBrowserEntryDescription> results;
    std::string query;

    char const* path_prefix() override;
    char const* name_text() override;
    void refresh(bool reset) override;
    std::int32_t entry_count() override;
    void get_entry(std::int32_t index, MultiBrowserEntryDescription& description) override;
    void open_entry(std::int32_t index) override;
    void set_path(engine::FilePath const& path) override;
    bool can_open_path(engine::FilePath const& path) override;
    std::string current_path_text() override;
};
}
