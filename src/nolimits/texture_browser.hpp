#pragma once

#include "engine/file_path.hpp"

namespace nolimits {

struct MultiBrowserDialog;

MultiBrowserDialog* open_texture_browser(char const* category, engine::FilePath const* base, bool select_base, bool preview_enabled, bool bitmap_only,
                                           bool portable_only);

}
