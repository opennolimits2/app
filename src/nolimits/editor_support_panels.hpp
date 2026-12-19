#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_types.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/editor_commands.hpp"
#include "nolimits/pick_change_flags.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {

struct MultiBrowserDialog;

MultiBrowserDialog* open_support_prefab_browser(bool library_enabled, char const* category, engine::FilePath const& base, bool select_base,
                                                  bool shows_protocol_paths);
PickChangeFlags support_parameter_change_flags(std::int32_t index);

}
