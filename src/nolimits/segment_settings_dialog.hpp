#pragma once

#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "nolimits/section.hpp"
#include "nolimits/setup_dialog.hpp"
#include "nolimits/track_tunnel.hpp"
#include "nolimits/wooden_support_options.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine::gui {
struct ComboBoxView;
}

namespace nolimits {
struct SegmentSettingsDialog : engine::gui::Dialog {
    explicit SegmentSettingsDialog(TunnelSurroundings new_surroundings);

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* event) override;
    void help_requested() override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;
    bool confirm_close(engine::gui::DialogResult reason) override;

    WoodenSupportOptions const* support_options = nullptr;
    SegmentSettings settings;
    std::uint32_t default_main_color;
    std::uint32_t default_tie_color;
    std::uint32_t default_rail_color;
    std::uint32_t default_handrails_color;
    std::uint32_t default_catwalk_color;
    std::int32_t default_spine_color_scheme;
    std::array<char const*, 8> spine_type_names;
    std::array<char const*, 8> spine_color_scheme_names;
    TunnelSurroundings surroundings;
    SetupOptionList tie_spacing_options;
    SetupOptionList tunnel_options;
    std::int32_t tie_spacing_choice;
    std::array<std::int32_t, 8> spine_type_item_indices;

    void update_color_controls();
    void edit_support_options();

private:
    static void fill_option_combo(engine::gui::ComboBoxView& combo, SetupOptionList const& list);
    static void add_tunnel_option(std::vector<SetupOption>& options, char const* name, TunnelType type, bool is_default);
};

}
