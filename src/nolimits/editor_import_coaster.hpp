#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/file_dialog_flag.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/editor.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {

bool choose_existing_files(char const* title, char const* default_extension, char const* identifier, engine::FilePath const* directory, char const* filter,
                           std::vector<engine::FilePath>* chosen, engine::RefObject* loader, engine::gui::FileDialogFlag const* flags);

}
