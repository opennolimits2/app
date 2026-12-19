#pragma once

#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/job_state.hpp"
#include "nolimits/package_builder.hpp"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace nolimits {
struct Park;
struct UsedPack;

struct PackageBuilderReference {
    std::unique_ptr<PackageBuilder> builder;

    PackageBuilderReference();
    PackageBuilderReference(PackageBuilderReference const&) = delete;
    PackageBuilderReference& operator=(PackageBuilderReference const&) = delete;
    ~PackageBuilderReference();
    bool has_errors() const;
    std::size_t file_count() const;
    engine::FilePath* file_at(std::size_t index) const;
    void add_additional_file(engine::FilePath const* path) const;
    void collect(engine::JobState* job, Park* park, engine::FilePath const* current_path, engine::FilePath const* park_file) const;
    bool write(engine::JobState* job, engine::FilePath const* package_path) const;
    void collect_used_packs(std::vector<UsedPack>* packs) const;
};
}
