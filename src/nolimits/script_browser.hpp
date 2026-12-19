#pragma once

#include "engine/file_path.hpp"

namespace nolimits {

struct MultiBrowserDialog;

MultiBrowserDialog* open_script_browser(bool library_enabled, char const* category, engine::FilePath const& base, bool select_base);

}
