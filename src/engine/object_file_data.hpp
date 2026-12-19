#pragma once

#include "engine/file_path.hpp"
#include "engine/wavefront_classes.hpp"

#include <string>

namespace engine {

void resolve_object_file_texture_path(FilePath& result, FilePath const& directory, std::string const& text);

}
