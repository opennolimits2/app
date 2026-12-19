#pragma once

#include "engine/background_job.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace engine::gui {
struct FileFilter;
}

namespace nolimits {
struct MultiBrowserEntryDescription;

struct MultiBrowserWatchedFolder {
    std::filesystem::path path;
    std::filesystem::file_time_type write_time;
};

using MultiBrowserWatchedFolders = std::vector<MultiBrowserWatchedFolder>;

struct MultiBrowserSearchScan : engine::BackgroundJob {
    MultiBrowserSearchScan(engine::FilePath const& root, std::int32_t favorite_index, std::shared_ptr<MultiBrowserWatchedFolders const> previous_folders);

    std::vector<engine::FilePath> paths;
    std::int32_t favorite_index = -1;
    engine::FilePath root;
    std::shared_ptr<MultiBrowserWatchedFolders const> previous_folders;
    std::shared_ptr<MultiBrowserWatchedFolders const> folders;
    bool scanned = false;

    void run() override;
    bool folders_changed() const;
};

struct MultiBrowserSearchScans : engine::RefObject {
    std::vector<engine::IntrusivePointer<MultiBrowserSearchScan>> scans;

    MultiBrowserSearchScan* scan_for_favorite(std::int32_t favorite_index) const;
};

struct MultiBrowserSearchIndex {
    explicit MultiBrowserSearchIndex(engine::FilePath const& root);

    engine::FilePath root;
    std::vector<engine::FilePath> paths;
    std::shared_ptr<MultiBrowserWatchedFolders const> folders;

    engine::IntrusivePointer<MultiBrowserSearchScan> start_scan(std::int32_t favorite_index) const;
    void search(float weight, MultiBrowserSearchScan* scan, std::vector<MultiBrowserEntryDescription>& results, std::vector<std::string> const& query_words,
                engine::gui::FileFilter const* file_filter);
};
}
