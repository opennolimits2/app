#pragma once

#include "engine/flags.hpp"

#include <cstdint>

namespace engine::gui {
enum class FileDialogFlag {
    open = 1u << 0,
    multiple_selection = 1u << 1,
    skip_overwrite_confirmation = 1u << 2,
    select_folder = 1u << 3,
    restrict_to_start_path = 1u << 4,
    opaque_preview = 1u << 5,
};
}

template <>
inline constexpr bool is_flag_enum<engine::gui::FileDialogFlag> = true;
