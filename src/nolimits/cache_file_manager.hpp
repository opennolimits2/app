#pragma once

#include "engine/file.hpp"
#include "engine/file_path.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nolimits {
struct CacheFileManager {
    engine::FilePath directory;
    std::string extension;
    std::int64_t maximum_size = 0;
    std::int64_t size = 0;
    bool obfuscated = false;

    CacheFileManager(engine::FilePath const& directory, char const* extension, bool obfuscated, std::int64_t maximum_size);
    std::int64_t compute_size();
    void trim(std::int64_t maximum);
    void cache_file_path(engine::FilePath const& path, engine::FilePath& result) const;
    engine::IntrusivePointer<engine::File> load_cached_file(engine::File* source, engine::FilePath const& path);
    void store_cached_file(engine::File* source, engine::File* destination);
    engine::IntrusivePointer<engine::File> read_cached_file(engine::FilePath const* path, bool remove_rejected, std::uint32_t size, void const* header);
    void write_cached_file(engine::File* file, engine::FilePath const* path, std::uint32_t size, void const* header);

private:
    static std::vector<engine::FilePath> cache_file_paths(engine::FilePath const& directory);
    static std::int32_t update_cache_entry_hit_count(engine::FilePath const& path, bool increase, bool halve);
};

struct CacheEntry {
    std::int64_t size = 0;
    engine::FilePath path;
    std::uint32_t hit_count = 0;
};


inline std::unique_ptr<CacheFileManager> cache_file_manager;
engine::FilePath const& cache_base_directory();
void create_cache_file_manager();
}
