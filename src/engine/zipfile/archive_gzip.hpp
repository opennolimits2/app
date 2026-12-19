#pragma once

#include "engine/file.hpp"

namespace engine::zipfile {

IntrusivePointer<File> create_file_from_gz(File* file);

}
