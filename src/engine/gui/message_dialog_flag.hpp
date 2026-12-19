#pragma once

#include "engine/flags.hpp"

#include <cstdint>

namespace engine::gui {
enum class MessageDialogFlag {
    ok = 1u << 0,
    ok_cancel = 1u << 1,
    yes_no = 1u << 2,
    yes_no_cancel = 1u << 3,
    info_icon = 1u << 5,
    warning_icon = 1u << 6,
    error_icon = 1u << 7,
    question_icon = 1u << 8,
    first_default = 1u << 9,
    second_default = 1u << 10,
    third_default = 1u << 11,
    markup_links = 1u << 12,
    icon_buttons = 1u << 13,
    close_cancels = 1u << 14,
};
}

template <>
inline constexpr bool is_flag_enum<engine::gui::MessageDialogFlag> = true;
