#include "nolimits/multi_browser_search_index.hpp"

#include "engine/unicode_normalization.hpp"
#include "engine/utf8_path.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/multi_browser_search_matcher.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace nolimits {
MultiBrowserSearchScan::MultiBrowserSearchScan(engine::FilePath const& root, std::int32_t favorite_index,
                                               std::shared_ptr<MultiBrowserWatchedFolders const> previous_folders)
    : favorite_index(favorite_index), root(root), previous_folders(std::move(previous_folders)) {}

bool MultiBrowserSearchScan::folders_changed() const {
    for (auto const& folder : *previous_folders) {
        std::error_code error;
        auto const write_time = std::filesystem::last_write_time(folder.path, error);
        if (error || write_time != folder.write_time) {
            return true;
        }
    }
    return false;
}

void MultiBrowserSearchScan::run() {
    if (previous_folders != nullptr && !folders_changed()) {
        return;
    }
    scanned = true;
    auto scanned_folders = std::make_shared<MultiBrowserWatchedFolders>();
    std::vector<engine::FilePath> pending{root};
    engine::FilePath name;
    while (!pending.empty()) {
        auto const directory = std::move(pending.back());
        pending.pop_back();
        auto const native = directory.native_path();
        std::error_code error;
        auto const write_time = std::filesystem::last_write_time(native, error);
        if (error) {
            continue;
        }
        scanned_folders->push_back({.path = native, .write_time = write_time});
        std::filesystem::directory_iterator entry(native, error);
        for (; !error && entry != std::filesystem::directory_iterator(); entry.increment(error)) {
            std::error_code status_error;
            auto const own_status = entry->symlink_status(status_error);
            if (status_error) {
                continue;
            }
            if (std::filesystem::is_symlink(own_status) && std::filesystem::is_directory(entry->status(status_error))) {
                continue;
            }
            name.assign_string(engine::normalized_nfc(engine::utf8_text(entry->path().filename())));
            engine::FilePath path;
            path.assign(directory);
            path.append_path(name);
            if (std::filesystem::is_directory(own_status)) {
                pending.push_back(std::move(path));
                continue;
            }
            paths.push_back(std::move(path));
        }
    }
    folders = std::move(scanned_folders);
}

MultiBrowserSearchScan* MultiBrowserSearchScans::scan_for_favorite(std::int32_t favorite_index) const {
    for (auto const& scan : scans) {
        if (scan->favorite_index == favorite_index) {
            return scan.get();
        }
    }
    return nullptr;
}

MultiBrowserSearchIndex::MultiBrowserSearchIndex(engine::FilePath const& root) : root(root) {}

engine::IntrusivePointer<MultiBrowserSearchScan> MultiBrowserSearchIndex::start_scan(std::int32_t favorite_index) const {
    engine::IntrusivePointer<MultiBrowserSearchScan> const scan{new MultiBrowserSearchScan(root, favorite_index, folders)};
    scan->enqueue(engine::BackgroundJobPriority::normal);
    return scan;
}

void MultiBrowserSearchIndex::search(float weight, MultiBrowserSearchScan* scan, std::vector<MultiBrowserEntryDescription>& results,
                                     std::vector<std::string> const& query_words, engine::gui::FileFilter const* file_filter) {
    if (scan != nullptr) {
        scan->wait_until_finished();
        if (scan->scanned) {
            paths.swap(scan->paths);
            folders = scan->folders;
        }
    }
    MultiBrowserSearchMatcher matcher;
    MultiBrowserEntryDescription description;
    for (auto const& path : paths) {
        description.name.clear();
        description.path.assign(path);
        auto const score = matcher.score(description, query_words, file_filter);
        if (score > 0.0f) {
            description.score = weight * score;
            results.push_back(description);
        }
    }
}
}
