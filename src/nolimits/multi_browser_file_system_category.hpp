#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/directory_listing.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/multi_browser_search_index.hpp"

#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace nolimits {
struct MultiBrowserFileSystemCategory : MultiBrowserCategory {
    MultiBrowserFileSystemCategory(char const* name, engine::FilePath const& directory, bool leaves_root, bool resets_to_root, bool shows_root);
    ~MultiBrowserFileSystemCategory() override;

    engine::gui::DirectoryListing listing;
    std::string name;
    std::string remembered_path_key;
    engine::FilePath root;
    bool leaves_root = false;
    bool resets_to_root = false;
    bool shows_root = false;
    std::string watched_directory;
    std::filesystem::file_time_type watched_write_time;
    std::unique_ptr<MultiBrowserSearchIndex> search_index;
    float search_weight = 0.0f;
    bool searchable = false;

    void set_searchable(float weight, bool enabled);
    bool set_location(engine::FilePath const& location) override;
    engine::FilePath location() override;
    engine::IntrusivePointer<engine::RefObject> start_search() override;
    void search(engine::RefObject* scan, std::vector<MultiBrowserEntryDescription>& results, std::vector<std::string> const& query_words,
                engine::gui::FileFilter const* file_filter) override;

    char const* name_text() override;
    char const* create_group_label() override;
    bool can_create_group() override;
    bool can_go_up() override;
    std::int32_t entry_count() override;
    void get_entry(std::int32_t index, MultiBrowserEntryDescription& description) override;
    std::string current_path_text() override;
    bool can_open_path(engine::FilePath const& path) override;
    void set_remembered_path_key(char const* key);
    bool create_group() override;
    void refresh(bool reset) override;
    bool go_up() override;
    bool directory_changed();
    void open_entry(std::int32_t index) override;
    void set_path(engine::FilePath const& path) override;
    void reset_path() override;

private:
    static engine::FilePath as_file_path(std::string const& text);
};
}
