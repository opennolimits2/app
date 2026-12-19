#pragma once

#include "engine/flags.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/ref_object.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace engine::gui {

struct DataExchange;

enum class StringEditFlag {
    password = 1u << 0,
    requires_input = 1u << 1,
    requires_path = 1u << 2,
    requires_file_name = 1u << 3,
    trims_text = 1u << 4,
    integer_text = 1u << 5,
};

}

template <>
inline constexpr bool is_flag_enum<engine::gui::StringEditFlag> = true;

namespace engine::gui {

struct StringEditDialog : Dialog {
    StringEditDialog(StringEditFlag const* flags, char const* title, char const* text, char const* initial_value, std::int32_t maximum_length);

    void exchange_data(DataExchange* exchange) override;

    std::string value;
    bool trims_text = false;
    bool requires_input = false;
    bool requires_path = false;
    bool requires_file_name = false;
    void add_to_content(View& child);
    static bool show_modal(StringEditFlag* buttons, char const* title, char const* text, std::string& value, std::int32_t maximum_length);
};

}
