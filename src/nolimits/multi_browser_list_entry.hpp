#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/directory_listing.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <cstdint>
#include <map>

namespace nolimits {
struct MultiBrowserListEntry : engine::RefObject {
    MultiBrowserListEntry(engine::FilePath const& path, std::int32_t entry_index, bool is_folder);

    engine::FilePath path;
    std::int32_t entry_index = 0;
    bool is_folder = false;
};
}
