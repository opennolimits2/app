#pragma once

#include "engine/file_path.hpp"

#include <cstdint>
#include <memory>

namespace nolimits {

struct MultiBrowserCategory;
struct MultiBrowserDialog;
struct MultiBrowserFileSystemCategory;

MultiBrowserDialog* obtain_park_browser(std::uint8_t const* mode);
std::unique_ptr<MultiBrowserFileSystemCategory> create_file_system_category(char const* name, engine::FilePath const& root, bool leaves_root,
                                                                              bool resets_to_root, bool shows_root);

}
