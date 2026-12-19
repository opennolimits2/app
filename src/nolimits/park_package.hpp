#pragma once

#include "engine/bitmap.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/intrusive_pointer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {
struct XMLTagElement;
}

namespace engine {

struct JobState;

}

namespace nolimits {

struct ParkPackageEntry {
    std::string name;
    std::string description;
    std::int32_t style_id = 0;
    bool has_style_id = false;
};

struct ParkPackage {
    engine::IntrusivePointer<engine::FileSystem> file_system;
    engine::IntrusivePointer<engine::Bitmap> embedded_preview_image;
    std::vector<ParkPackageEntry> entries;
    std::string description;
    engine::FilePath package_path;
    engine::FilePath files_prefix;
    engine::FilePath park_file;
    engine::FilePath preview_image;
    bool mounted = false;
    bool loading_panel_at_bottom = true;
    bool encrypted = false;

    ParkPackage() = default;
    ParkPackage(ParkPackage const&) = delete;
    ParkPackage& operator=(ParkPackage const&) = delete;
    ~ParkPackage();

    bool mount_package(engine::FilePath const& path);
    void register_file_system();
    bool read_index(engine::JobState& job);
    bool open(engine::JobState& job, engine::FilePath const& path, bool mounts);
    void unregister_file_system();
    bool close();
    static bool extract(engine::JobState& job, engine::FilePath const& package_path, engine::FilePath const& directory);

private:
    static bool assign_valid_path(engine::XMLTagElement const* parent, char const* name, engine::FilePath& path);
};

}
