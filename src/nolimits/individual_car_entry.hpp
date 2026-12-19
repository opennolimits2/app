#pragma once

#include "engine/chunked_file.hpp"
#include "engine/file_path.hpp"
#include "nolimits/various_types.hpp"

#include <cstdint>

namespace nolimits {
using engine::FilePath;

struct IndividualCarEntry {
    FilePath path;
    std::uint32_t value = 0;

    IndividualCarEntry() = default;
    IndividualCarEntry(FilePath const& entry_path, std::uint32_t entry_value) : path(entry_path), value(entry_value) {}
};
}
