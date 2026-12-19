#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/directory_listing.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/multi_browser_search_index.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nolimits {
struct MultiBrowserRecentOrFavoritesItem {
    engine::FilePath path;
    bool is_folder = false;
    std::unique_ptr<MultiBrowserSearchIndex> search_index;

    bool sorts_before(MultiBrowserRecentOrFavoritesItem const& other) const;
};

struct MultiBrowserRecentOrFavoritesCategory : MultiBrowserCategory {
    explicit MultiBrowserRecentOrFavoritesCategory(bool favorites);

    std::vector<MultiBrowserRecentOrFavoritesItem> items;
    bool favorites = false;

    void remove_invalid_items(bool checks_existence);
    bool remove_path(engine::FilePath const& path);
    bool has_path(engine::FilePath const& path) const;

    char const* path_prefix() override;
    engine::IntrusivePointer<engine::RefObject> start_search() override;
    void search(engine::RefObject* scan, std::vector<MultiBrowserEntryDescription>& results, std::vector<std::string> const& query_words,
                engine::gui::FileFilter const* file_filter) override;

    char const* name_text() override;
    bool can_remove() override;
    bool can_create_group() override;
    bool create_group() override;
    char const* create_group_label() override;
    bool can_add_to_favorites() override;
    void open_entry(std::int32_t index) override;
    void set_path(engine::FilePath const& path) override;
    std::int32_t entry_count() override;
    void get_entry(std::int32_t index, MultiBrowserEntryDescription& description) override;
    std::string current_path_text() override;
    bool can_open_path(engine::FilePath const& path) override;
    void refresh(bool reset) override;
    bool remove_entries(std::vector<std::int32_t> const& indices) override;
};
}
