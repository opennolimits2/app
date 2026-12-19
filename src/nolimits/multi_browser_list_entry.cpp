#include "nolimits/multi_browser_list_entry.hpp"

#include "engine/file_path.hpp"
#include "nolimits/main.hpp"

#include <cstdint>

namespace nolimits {
MultiBrowserListEntry::MultiBrowserListEntry(engine::FilePath const& path, std::int32_t entry_index, bool is_folder)
    : path(path), entry_index(entry_index), is_folder(is_folder) {}
}
