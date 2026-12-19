#include "nolimits/multi_browser_file_system_category.hpp"

#include "engine/allege.hpp"
#include "engine/file.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/main.hpp"
#include "nolimits/multi_browser.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <system_error>
#include <vector>

namespace nolimits {
engine::FilePath MultiBrowserFileSystemCategory::as_file_path(std::string const& text) {
    engine::FilePath path;
    path.text = text;
    return path;
}

char const* MultiBrowserFileSystemCategory::name_text() {
    return name.c_str();
}

char const* MultiBrowserFileSystemCategory::create_group_label() {
    return "New Folder";
}

bool MultiBrowserFileSystemCategory::can_create_group() {
    return listing.is_read_only() == 0;
}

bool MultiBrowserFileSystemCategory::can_go_up() {
    if (!leaves_root && listing.path.component_count() <= root.component_count()) {
        return false;
    }
    return listing.can_go_up();
}

std::int32_t MultiBrowserFileSystemCategory::entry_count() {
    auto const directories = listing.directory_count();
    auto const total = listing.file_count() + directories;
    ASSERT(total < std::size_t(INT32_MAX));
    return static_cast<std::int32_t>(total);
}

void MultiBrowserFileSystemCategory::get_entry(std::int32_t index, MultiBrowserEntryDescription& description) {
    if (index < 0) {
        return;
    }
    auto const position = static_cast<std::size_t>(static_cast<std::uint32_t>(index));
    engine::FileFind const* found = nullptr;
    auto is_folder = false;
    if (position < listing.directory_count()) {
        found = listing.directory_at(position);
        description.path.assign(as_file_path(found->path));
        description.name = found->link_name;
        is_folder = true;
    } else {
        auto const file_position = static_cast<std::size_t>(static_cast<std::int64_t>(index - static_cast<std::int32_t>(listing.directory_count())));
        if (listing.file_count() <= file_position) {
            return;
        }
        found = listing.file_at(file_position);
        description.path.assign(as_file_path(found->path));
        description.name = found->link_name;
    }
    description.is_folder = is_folder;
    description.hidden = found->hidden;
    description.write_protected = found->write_protected;
    description.user_entry = false;
}

std::string MultiBrowserFileSystemCategory::current_path_text() {
    std::string text;
    listing.path.get_text(text);
    return text;
}

bool MultiBrowserFileSystemCategory::can_open_path(engine::FilePath const& path) {
    if (path.text.empty() || path.text.front() != '/') {
        return false;
    }
    if (!leaves_root && path.component_count() <= root.component_count()) {
        return false;
    }
    engine::FilePath relative;
    if (!leaves_root && !path.make_relative(root, relative, false)) {
        return false;
    }
    if (!engine::File::path_exists(path)) {
        return false;
    }
    return !engine::File::path_is_directory(path);
}

void MultiBrowserFileSystemCategory::set_remembered_path_key(char const* key) {
    if (key != nullptr) {
        remembered_path_key.assign(key);
        return;
    }
    remembered_path_key.clear();
}

void MultiBrowserFileSystemCategory::refresh(bool) {
    listing.outdated = true;
    listing.list();
}

bool MultiBrowserFileSystemCategory::go_up() {
    if (!can_go_up()) {
        return false;
    }
    if (!listing.go_up()) {
        return false;
    }
    listing.list();
    return true;
}

bool MultiBrowserFileSystemCategory::directory_changed() {
    std::error_code error;
    auto const write_time = std::filesystem::last_write_time(std::filesystem::path(listing.path.text), error);
    if (error) {
        return false;
    }
    if (watched_directory != listing.path.text) {
        watched_directory = listing.path.text;
        watched_write_time = write_time;
        return false;
    }
    if (watched_write_time == write_time) {
        return false;
    }
    watched_write_time = write_time;
    return true;
}

void MultiBrowserFileSystemCategory::open_entry(std::int32_t index) {
    if (index < 0) {
        return;
    }
    auto const position = static_cast<std::size_t>(static_cast<std::uint32_t>(index));
    if (listing.directory_count() <= position) {
        return;
    }
    auto const* directory = listing.directory_at(position);
    listing.set_path(as_file_path(directory->path));
    listing.list();
}

void MultiBrowserFileSystemCategory::set_path(engine::FilePath const& path) {
    if (path.component_count() < 1) {
        return;
    }
    auto directory = path;
    directory.reduce_to_directory();
    if (directory.text != listing.path.text) {
        listing.set_path(directory);
    }
}

void MultiBrowserFileSystemCategory::reset_path() {
    if (search_index == nullptr && searchable && engine::File::path_exists(root)) {
        search_index = std::make_unique<MultiBrowserSearchIndex>(root);
    }
    if (!resets_to_root) {
        return;
    }
    listing.set_path_or_current_directory(root);
}

MultiBrowserFileSystemCategory::MultiBrowserFileSystemCategory(char const* name, engine::FilePath const& directory, bool leaves_root,
                                                                   bool resets_to_root, bool shows_root)
    : name(name), root(directory), leaves_root(leaves_root), resets_to_root(resets_to_root), shows_root(shows_root) {
    listing.outdated = true;
    listing.set_path_or_current_directory(directory);
}

MultiBrowserFileSystemCategory::~MultiBrowserFileSystemCategory() = default;

bool MultiBrowserFileSystemCategory::set_location(engine::FilePath const& location) {
    listing.set_path(location);
    listing.list();
    return true;
}

engine::FilePath MultiBrowserFileSystemCategory::location() {
    return listing.path;
}

void MultiBrowserFileSystemCategory::set_searchable(float weight, bool enabled) {
    if (!shows_root || searchable == enabled) {
        return;
    }
    searchable = enabled;
    search_weight = weight;
}

engine::IntrusivePointer<engine::RefObject> MultiBrowserFileSystemCategory::start_search() {
    if (search_index == nullptr && searchable && engine::File::path_exists(root)) {
        search_index = std::make_unique<MultiBrowserSearchIndex>(root);
    }
    if (search_index == nullptr) {
        return {};
    }
    auto scan = search_index->start_scan(-1);
    return engine::IntrusivePointer<engine::RefObject>::retained(scan.get());
}

void MultiBrowserFileSystemCategory::search(engine::RefObject* scan, std::vector<MultiBrowserEntryDescription>& results,
                                            std::vector<std::string> const& query_words, engine::gui::FileFilter const* file_filter) {
    if (!searchable || !engine::File::path_exists(root) || search_index == nullptr) {
        return;
    }
    search_index->search(search_weight, dynamic_cast<MultiBrowserSearchScan*>(scan), results, query_words, file_filter);
}

bool MultiBrowserFileSystemCategory::create_group() {
    engine::FilePath created_path;
    auto const created = listing.create_folder(created_path);
    if (created) {
        refresh(false);
    }
    return created;
}
}
