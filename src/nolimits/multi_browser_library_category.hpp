#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/directory_listing.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/multi_browser_entry.hpp"
#include "nolimits/multi_browser_library.hpp"
#include "nolimits/multi_browser_search_matcher.hpp"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace nolimits {
struct MultiBrowserLibraryCategory : MultiBrowserCategory {
    MultiBrowserLibraryCategory(MultiBrowserLibrary* library, char const* path);
    ~MultiBrowserLibraryCategory() override;

    engine::IntrusivePointer<MultiBrowserLibrary> library;
    engine::FilePath path;

    char const* name_text() override;
    void refresh(bool reset) override;
    bool can_create_group() override;
    bool can_remove() override;
    bool can_add_entry() override;
    char const* add_entry_label() override;
    bool has_entry_filter() override;
    bool can_go_up() override;
    bool go_up() override;
    MultiBrowserEntry* current_group();
    std::int32_t entry_count() override;
    void get_entry(std::int32_t index, MultiBrowserEntryDescription& description) override;
    void open_entry(std::int32_t index) override;
    std::string current_path_text() override;
    bool matches_entry_filter(engine::FilePath const& group_name, void const* file_filter) override;
    bool find_link_group(engine::FilePath const& link, MultiBrowserEntry const* group, engine::FilePath& group_path) const;
    bool can_open_path(engine::FilePath const& link) override;
    void set_path(engine::FilePath const& link) override;
    bool create_group() override;
    bool remove_entries(std::vector<std::int32_t> const& indices) override;
    std::int32_t add_entry(engine::FilePath const& path) override;
    void search(engine::RefObject* scan, std::vector<MultiBrowserEntryDescription>& results, std::vector<std::string> const& query_words,
                engine::gui::FileFilter const* file_filter) override;
    char const* path_prefix() override;
    bool set_location(engine::FilePath const& location) override;
    engine::FilePath location() override;

private:
    static void search_group(MultiBrowserEntry const* group, MultiBrowserSearchMatcher& matcher, MultiBrowserEntryDescription& description,
                             std::vector<MultiBrowserEntryDescription>& results, std::vector<std::string> const& query_words,
                             engine::gui::FileFilter const* file_filter);
};
}
