#include "nolimits/package_builder_reference.hpp"

#include "engine/allege.hpp"
#include "engine/nlvm/class_file_cache.hpp"
#include "nolimits/package_builder.hpp"
#include "nolimits/packages.hpp"
#include "nolimits/park_file.hpp"
#include "nolimits/park_write_chunks.hpp"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace nolimits {
PackageBuilderReference::PackageBuilderReference() : builder(std::make_unique<PackageBuilder>()) {}

PackageBuilderReference::~PackageBuilderReference() = default;

bool PackageBuilderReference::has_errors() const {
    return builder->has_errors;
}

std::size_t PackageBuilderReference::file_count() const {
    return builder->absolute_files.size();
}

engine::FilePath* PackageBuilderReference::file_at(std::size_t index) const {
    auto const count = builder->absolute_files.size();
    ASSERT_VECTOR_INDEX(index, count);
    return builder->absolute_files.data() + index;
}

void PackageBuilderReference::add_additional_file(engine::FilePath const* path) const {
    builder->additional_files.emplace_back(*path);
}

void PackageBuilderReference::collect(engine::JobState* job, Park* park, engine::FilePath const* current_path, engine::FilePath const* park_file) const {
    builder->collect_files(job, park, current_path, park_file);
}

bool PackageBuilderReference::write(engine::JobState* job, engine::FilePath const* package_path) const {
    return builder->write(job, package_path);
}

void PackageBuilderReference::collect_used_packs(std::vector<UsedPack>* packs) const {
    builder->collect_used_packs(packs);
}
}
