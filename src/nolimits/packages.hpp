#pragma once

#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "nolimits/park_file.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
struct MultiBrowserLibrary;

struct PackageAlias {
    engine::FilePath alias;
    engine::FilePath target;
};

struct PackageLink {
    std::string library_entry;
    engine::FilePath file;
    std::string synonym;
    std::string tags;
    bool downloadable_content = false;
};

void mount_development_data(engine::FilePath const& path);
void mount_data_folder(engine::FilePath const& directory, bool mount_unindexed_as_base, bool report_corrupted, bool append);
void add_package_alias(std::vector<PackageAlias>& aliases, engine::FilePath const& alias, engine::FilePath const& target);
bool parse_package_index(engine::FilePath const& root, engine::File* index_file, UsedPack& package, std::vector<PackageAlias>& aliases,
                         std::vector<PackageLink>& links);
std::vector<UsedPack>& used_packs();
}
