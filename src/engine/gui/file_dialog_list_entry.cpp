#include "engine/gui/file_dialog_list_entry.hpp"

#include "engine/file_path.hpp"

#include <string>

namespace engine::gui {
FileDialogListEntry::FileDialogListEntry(std::string const& entry_path, bool directory) : path(entry_path), is_directory(directory) {}
}
