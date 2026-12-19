#pragma once

#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "nolimits/car_setup.hpp"
#include "nolimits/setup_dialog.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {
struct IndividualCarSetupDialog : engine::gui::Dialog {
    struct ColorEntry {
        char const* field;
        char const* check_box;
        engine::PackedColor* color;
        engine::PackedColor const* inherited_color;
        std::uint32_t part;
    };

    explicit IndividualCarSetupDialog(std::int32_t new_option_count);

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* event) override;
    bool handle_pressed(engine::gui::GUIObject* source) override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;
    bool confirm_close(engine::gui::DialogResult reason) override;

    CarSetup setup;
    CarSetup inherited_setup;
    std::string accent_color_title;
    std::string second_accent_color_title;
    std::string wheel_color_title;
    std::string second_wheel_color_title;
    std::string floor_color_title;
    std::int32_t option_count;
    std::array<engine::FilePath, 0x6> texture_paths;
    bool updating = false;
    std::array<ColorEntry, 10> color_entries;

    void browse_texture(std::int32_t index);
};
}
