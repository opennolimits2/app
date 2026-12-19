#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/directory_listing.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <cstdint>
#include <string>

namespace engine::gui {
struct FileDialogListEntry : RefObject {
    FileDialogListEntry(std::string const& entry_path, bool directory);

    FilePath path;
    bool is_directory = false;
};
}
