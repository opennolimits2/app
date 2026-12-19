#include "nolimits/multi_browser_recent_or_favorites_category.hpp"

#include "engine/allege.hpp"
#include "engine/file.hpp"
#include "engine/string_tools.hpp"
#include "nolimits/main.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/multi_browser_search_matcher.hpp"
#include "nolimits/setup_dialog.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
bool MultiBrowserRecentOrFavoritesItem::sorts_before(MultiBrowserRecentOrFavoritesItem const& other) const {
    if (is_folder != other.is_folder) {
        return is_folder;
    }
    engine::FilePath name;
    engine::FilePath other_name;
    path.get_file_name(name.text);
    name.remove_extension();
    other.path.get_file_name(other_name.text);
    other_name.remove_extension();
    auto const order = engine::compare_case_insensitive(name.text.c_str(), other_name.text.c_str());
    if (order != 0) {
        return order < 0;
    }
    std::string extension;
    std::string other_extension;
    path.get_extension(extension);
    other.path.get_extension(other_extension);
    return engine::compare_case_insensitive(extension.c_str(), other_extension.c_str()) < 0;
}

MultiBrowserRecentOrFavoritesCategory::MultiBrowserRecentOrFavoritesCategory(bool favorites) : favorites(favorites) {}

void MultiBrowserRecentOrFavoritesCategory::remove_invalid_items(bool checks_existence) {
    for (auto count = items.size(); count > 0; --count) {
        auto const index = count - 1;
        auto const& path = items[index].path;
        if (!path.text.empty() && (!checks_existence || engine::File::path_exists(path))) {
            continue;
        }
        items.erase(items.begin() + static_cast<std::ptrdiff_t>(index));
    }
}

bool MultiBrowserRecentOrFavoritesCategory::remove_path(engine::FilePath const& path) {
    for (auto count = items.size(); count > 0; --count) {
        auto const index = count - 1;
        if (items[index].path.compare_case_insensitive(path) != 0) {
            continue;
        }
        items.erase(items.begin() + static_cast<std::ptrdiff_t>(index));
        return true;
    }
    return false;
}

bool MultiBrowserRecentOrFavoritesCategory::has_path(engine::FilePath const& path) const {
    return std::any_of(items.begin(), items.end(),
                       [&path](MultiBrowserRecentOrFavoritesItem const& item) { return item.path.compare_case_insensitive(path) == 0; });
}

char const* MultiBrowserRecentOrFavoritesCategory::name_text() {
    return favorites ? "Favorites" : "Recent";
}

bool MultiBrowserRecentOrFavoritesCategory::can_remove() {
    return true;
}

bool MultiBrowserRecentOrFavoritesCategory::can_add_to_favorites() {
    return !favorites;
}

bool MultiBrowserRecentOrFavoritesCategory::can_create_group() {
    return favorites;
}

char const* MultiBrowserRecentOrFavoritesCategory::create_group_label() {
    return "Add Folder";
}

bool MultiBrowserRecentOrFavoritesCategory::create_group() {
    if (!favorites) {
        return false;
    }
    engine::FilePath const initial;
    engine::FilePath folder;
    if (!choose_folder_dialog("Select Folder", "ff5cc332-d32e-4935-a401-cde3e5ae086b", &initial, &folder) || folder.text.empty() || dialog == nullptr ||
        !dialog->add_favorite(folder, true)) {
        return false;
    }
    refresh(false);
    return true;
}

void MultiBrowserRecentOrFavoritesCategory::open_entry(std::int32_t index) {
    if (index < 0 || items.size() <= static_cast<std::size_t>(index)) {
        return;
    }
    auto const& item = items[static_cast<std::size_t>(index)];
    if (!item.is_folder || dialog == nullptr) {
        return;
    }
    dialog->open_folder_in_file_system(item.path);
}

void MultiBrowserRecentOrFavoritesCategory::set_path(engine::FilePath const&) {}

std::int32_t MultiBrowserRecentOrFavoritesCategory::entry_count() {
    auto const count = items.size();
    ASSERT(count < std::size_t(INT32_MAX));
    return static_cast<std::int32_t>(count);
}

void MultiBrowserRecentOrFavoritesCategory::get_entry(std::int32_t index, MultiBrowserEntryDescription& description) {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    auto const count = items.size();
    ASSERT_VECTOR_INDEX(position, count);
    auto const& item = items[position];
    description.name.clear();
    description.path.assign(item.path);
    description.is_folder = item.is_folder;
    description.hidden = false;
    description.write_protected = true;
    description.user_entry = false;
    if (!item.is_folder) {
        description.tooltip.clear();
        return;
    }
    engine::FilePath folder(item.path);
    folder.reduce_to_directory();
    description.tooltip = folder.text;
}

char const* MultiBrowserRecentOrFavoritesCategory::path_prefix() {
    return favorites ? "Favorites://" : "Recent://";
}

std::string MultiBrowserRecentOrFavoritesCategory::current_path_text() {
    return path_prefix();
}

bool MultiBrowserRecentOrFavoritesCategory::can_open_path(engine::FilePath const& path) {
    return std::any_of(items.begin(), items.end(), [&path](MultiBrowserRecentOrFavoritesItem const& item) { return item.path.text == path.text; });
}

void MultiBrowserRecentOrFavoritesCategory::refresh(bool) {
    remove_invalid_items(true);
    if (!favorites) {
        return;
    }
    std::sort(items.begin(), items.end(),
              [](MultiBrowserRecentOrFavoritesItem const& left, MultiBrowserRecentOrFavoritesItem const& right) { return left.sorts_before(right); });
}

bool MultiBrowserRecentOrFavoritesCategory::remove_entries(std::vector<std::int32_t> const& indices) {
    ASSERT(indices.size() < std::size_t(INT32_MAX));
    auto removed = false;
    for (auto const index : indices) {
        if (index < 0 || items.size() <= static_cast<std::size_t>(index)) {
            continue;
        }
        items[static_cast<std::size_t>(index)].path.clear();
        removed = true;
    }
    if (!removed) {
        return false;
    }
    remove_invalid_items(false);
    return true;
}

engine::IntrusivePointer<engine::RefObject> MultiBrowserRecentOrFavoritesCategory::start_search() {
    if (!favorites) {
        return {};
    }
    engine::IntrusivePointer<MultiBrowserSearchScans> folder_scans;
    auto const count = items.size();
    for (std::size_t position = 0; position < count; ++position) {
        auto& item = items[position];
        if (!item.is_folder || !engine::File::path_exists(item.path) || !engine::File::path_is_directory(item.path)) {
            continue;
        }
        if (item.search_index == nullptr) {
            item.search_index = std::make_unique<MultiBrowserSearchIndex>(item.path);
        }
        if (folder_scans == nullptr) {
            folder_scans = engine::IntrusivePointer<MultiBrowserSearchScans>{new MultiBrowserSearchScans()};
        }
        folder_scans->scans.push_back(item.search_index->start_scan(static_cast<std::int32_t>(position)));
    }
    return engine::IntrusivePointer<engine::RefObject>::retained(folder_scans.get());
}

void MultiBrowserRecentOrFavoritesCategory::search(engine::RefObject* scan, std::vector<MultiBrowserEntryDescription>& results,
                                                   std::vector<std::string> const& query_words, engine::gui::FileFilter const* file_filter) {
    if (!favorites) {
        return;
    }
    auto const* const folder_scans = dynamic_cast<MultiBrowserSearchScans*>(scan);
    MultiBrowserSearchMatcher matcher;
    MultiBrowserEntryDescription description;
    auto const count = entry_count();
    for (std::int32_t index = 0; index < count; ++index) {
        get_entry(index, description);
        if (!description.is_folder) {
            auto const score = matcher.score(description, query_words, file_filter);
            if (score > 0.0f) {
                description.score = score;
                results.push_back(description);
            }
            continue;
        }
        auto* const search_index = items[static_cast<std::size_t>(index)].search_index.get();
        if (search_index == nullptr) {
            continue;
        }
        auto* const folder_scan = folder_scans != nullptr ? folder_scans->scan_for_favorite(index) : nullptr;
        search_index->search(1.0f, folder_scan, results, query_words, file_filter);
    }
}
}
