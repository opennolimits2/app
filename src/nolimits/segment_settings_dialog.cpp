#include "nolimits/wooden_supports_generator_local_dialog.hpp"
#include "nolimits/segment_settings_dialog.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui_combo_box_view.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_window.hpp"
#include "nolimits/main.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/park_file.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <new>
#include <string>
#include <vector>

namespace nolimits {
namespace {
constexpr std::uint32_t SPINE_SLOT_COUNT = 8;
}

void SegmentSettingsDialog::fill_option_combo(engine::gui::ComboBoxView& combo, SetupOptionList const& list) {
    combo.clear_items(false);
    for (auto const& option : list.options) {
        combo.add_item(option.name.c_str(), false);
    }
    combo.refresh_items();
}

void SegmentSettingsDialog::add_tunnel_option(std::vector<SetupOption>& options, char const* name, TunnelType type, bool is_default) {
    add_option(options, name, static_cast<std::uint8_t>(type), is_default);
}

SegmentSettingsDialog::SegmentSettingsDialog(TunnelSurroundings new_surroundings) : surroundings(new_surroundings) {
    auto& tie_spacing = tie_spacing_options.options;
    add_option(tie_spacing, "Lowest Stress", 1, false);
    add_option(tie_spacing, "Lower Stress", 2, false);
    add_option(tie_spacing, "Low Stress", 3, false);
    add_option(tie_spacing, "Normal", 0, true);
    add_option(tie_spacing, "High Stress", 4, false);
    add_option(tie_spacing, "Highest Stress", 5, false);
    auto& tunnels = tunnel_options.options;
    if (surroundings == TunnelSurroundings::station) {
        add_tunnel_option(tunnels, "None", TunnelType::none, false);
        add_tunnel_option(tunnels, "Virtual", TunnelType::virtual_tunnel, true);
        add_tunnel_option(tunnels, "Virtual (No SoundFX)", TunnelType::virtual_tunnel_without_sound, false);
    } else if (surroundings == TunnelSurroundings::special_track) {
        add_tunnel_option(tunnels, "None", TunnelType::none, false);
        add_tunnel_option(tunnels, "Virtual (No SoundFX)", TunnelType::virtual_tunnel_without_sound, false);
    } else {
        add_tunnel_option(tunnels, "None", TunnelType::none, false);
        add_tunnel_option(tunnels, "Steel", TunnelType::steel, true);
        add_tunnel_option(tunnels, "Wooden", TunnelType::wooden, false);
        add_tunnel_option(tunnels, "Round Concrete", TunnelType::round_concrete, false);
        add_tunnel_option(tunnels, "Rectangular Concrete", TunnelType::rectangular_concrete, false);
        add_tunnel_option(tunnels, "Virtual", TunnelType::virtual_tunnel, false);
        add_tunnel_option(tunnels, "Virtual No SoundFX", TunnelType::virtual_tunnel_without_sound, false);
    }
    tie_spacing_choice = tie_spacing_options.index_from_value(tie_spacing_options.mapped_value(0));
    engine::FilePath const layout_path("base:data/gui/editor/track/segmentsettings.xml");
    load_path(layout_path, true);
    spine_type_names = {};
    spine_color_scheme_names = {};
}

void SegmentSettingsDialog::update_controls() {
    auto* const window = this;
    auto spine_type_view = window->find_combo_box_view("spinetype.combobox");
    if (spine_type_view.get() != nullptr) {
        spine_type_view->clear_items(false);
        std::int32_t item_count = 0;
        for (std::uint32_t slot = 0; slot != SPINE_SLOT_COUNT; ++slot) {
            if (spine_type_names[slot] == nullptr) {
                spine_type_item_indices[slot] = -1;
                continue;
            }
            spine_type_view->add_item(spine_type_names[slot], false);
            spine_type_item_indices[slot] = item_count;
            ++item_count;
        }
        spine_type_view->refresh_items();
    }
    auto tie_spacing_view = window->find_combo_box_view("tiespacing.combobox");
    spine_type_view.reset();
    if (tie_spacing_view.get() != nullptr) {
        fill_option_combo(*tie_spacing_view.get(), tie_spacing_options);
    }
    auto tunnel_view = window->find_combo_box_view("tunnel.combobox");
    tie_spacing_view.reset();
    if (tunnel_view.get() != nullptr) {
        fill_option_combo(*tunnel_view.get(), tunnel_options);
    }
    auto scheme_view = window->find_combo_box_view("spinecolorscheme.combobox");
    tunnel_view.reset();
    std::int32_t scheme_count = 1;
    if (scheme_view.get() != nullptr) {
        scheme_view->clear_items(false);
        std::uint32_t slot = 0;
        for (; slot != SPINE_SLOT_COUNT; ++slot) {
            if (spine_color_scheme_names[slot] == nullptr) {
                break;
            }
            scheme_view->add_item(spine_color_scheme_names[slot], false);
        }
        if (slot == SPINE_SLOT_COUNT) {
            scheme_count = static_cast<std::int32_t>(SPINE_SLOT_COUNT);
        } else if (slot == 0) {
            scheme_view->add_item("Standard", false);
            scheme_count = 1;
        } else {
            scheme_count = static_cast<std::int32_t>(slot);
        }
        scheme_view->refresh_items();
    }
    auto const limited_scheme = settings.spine_color_scheme < scheme_count - 1 ? settings.spine_color_scheme : scheme_count - 1;
    settings.spine_color_scheme = settings.spine_color_scheme > 0 ? limited_scheme : 0;
    tie_spacing_choice = tie_spacing_options.index_from_value(tie_spacing_options.mapped_value(settings.tie_spacing));
    Dialog::update_controls();
    update_color_controls();
}

void SegmentSettingsDialog::update_color_controls() {
    auto* const window = this;
    auto hidden = false;
    auto checked = false;
    window->get_view_boolean("hide.checkbox", &hidden);
    for (auto const* identifier : {"railscolor.checkbox", "crosstiescolor.checkbox", "mainspinecolor.checkbox", "handrailscolor.checkbox",
                                   "catwalkscolor.checkbox", "spinecolorscheme.checkbox"}) {
        window->set_view_enabled(identifier, !hidden);
    }
    if (window->get_view_boolean("railscolor.checkbox", &checked)) {
        window->set_view_enabled("rails.colorfield", !hidden && checked);
        if (!checked) {
            window->set_view_color("rails.colorfield", default_rail_color);
        }
    }
    if (window->get_view_boolean("crosstiescolor.checkbox", &checked)) {
        window->set_view_enabled("crossties.colorfield", !hidden && checked);
        if (!checked) {
            window->set_view_color("crossties.colorfield", default_tie_color);
        }
    }
    if (window->get_view_boolean("mainspinecolor.checkbox", &checked)) {
        window->set_view_enabled("mainspine.colorfield", !hidden && checked);
        if (!checked) {
            window->set_view_color("mainspine.colorfield", default_main_color);
        }
    }
    if (window->get_view_boolean("handrailscolor.checkbox", &checked)) {
        window->set_view_enabled("handrails.colorfield", !hidden && checked);
        if (!checked) {
            window->set_view_color("handrails.colorfield", default_handrails_color);
        }
    }
    if (window->get_view_boolean("catwalkscolor.checkbox", &checked)) {
        window->set_view_enabled("catwalk.colorfield", !hidden && checked);
        if (!checked) {
            window->set_view_color("catwalk.colorfield", default_catwalk_color);
        }
    }
    if (window->get_view_boolean("spinecolorscheme.checkbox", &checked)) {
        window->set_view_enabled("spinecolorscheme.combobox", !hidden && checked);
        if (!checked) {
            window->set_view_integer("spinecolorscheme.combobox", default_spine_color_scheme);
        }
    }
    auto left_catwalk = false;
    auto right_catwalk = false;
    if (window->get_view_boolean("leftcatwalk.checkbox", &left_catwalk) && window->get_view_boolean("rightcatwalk.checkbox", &right_catwalk)) {
        window->set_view_enabled("transparentcatwalks.checkbox", left_catwalk || right_catwalk);
    }
}

void SegmentSettingsDialog::exchange_data(engine::gui::DataExchange* exchange) {
    using namespace engine::gui;
    exchange->check_box("railscolor.checkbox", &settings.overrides_rail_color);
    exchange->check_box("crosstiescolor.checkbox", &settings.overrides_tie_color);
    exchange->check_box("mainspinecolor.checkbox", &settings.overrides_main_color);
    exchange->check_box("handrailscolor.checkbox", &settings.overrides_handrails_color);
    exchange->check_box("catwalkscolor.checkbox", &settings.overrides_catwalk_color);
    exchange->check_box("spinecolorscheme.checkbox", &settings.overrides_spine_color_scheme);
    exchange->check_box("leftraillights.checkbox", &settings.left_rail_lights);
    exchange->color("leftraillights.color", &settings.rail_lights_colors[0]);
    exchange->check_box("rightraillights.checkbox", &settings.right_rail_lights);
    exchange->color("rightraillights.color", &settings.rail_lights_colors[1]);
    exchange->check_box("hide.checkbox", &settings.hidden);
    exchange->check_box("leftcatwalk.checkbox", &settings.left_catwalk);
    exchange->check_box("rightcatwalk.checkbox", &settings.right_catwalk);
    exchange->check_box("transparentcatwalks.checkbox", &settings.transparent_catwalks);
    exchange->color("rails.colorfield", &settings.rail_color);
    exchange->color("crossties.colorfield", &settings.tie_color);
    exchange->color("mainspine.colorfield", &settings.main_color);
    exchange->color("handrails.colorfield", &settings.handrails_color);
    exchange->color("catwalk.colorfield", &settings.catwalk_color);
    if (exchange->direction == DataExchangeDirection::to_controls) {
        std::int32_t item_index = -1;
        if (static_cast<std::uint32_t>(settings.style_slot) < SPINE_SLOT_COUNT) {
            item_index = spine_type_item_indices[static_cast<std::uint32_t>(settings.style_slot)];
        }
        exchange->integer("spinetype.combobox", &item_index);
    } else if (exchange->direction == DataExchangeDirection::from_controls) {
        std::int32_t item_index = -1;
        exchange->integer("spinetype.combobox", &item_index);
        if (static_cast<std::uint32_t>(item_index) > SPINE_SLOT_COUNT - 1) {
            settings.style_slot = 0;
        } else {
            for (std::uint32_t slot = 0; slot != SPINE_SLOT_COUNT; ++slot) {
                if (spine_type_item_indices[slot] == item_index) {
                    settings.style_slot = static_cast<std::int32_t>(slot);
                    break;
                }
            }
        }
    }
    exchange->integer("tiespacing.combobox", &tie_spacing_choice);
    exchange->integer("spinecolorscheme.combobox", &settings.spine_color_scheme);
    auto tunnel_item = tunnel_options.index_from_value(tunnel_options.mapped_value(static_cast<std::uint8_t>(settings.tunnel)));
    exchange->integer("tunnel.combobox", &tunnel_item);
    settings.tunnel = static_cast<TunnelType>(tunnel_options.value_at(tunnel_item));
}

bool SegmentSettingsDialog::confirm_close(engine::gui::DialogResult reason) {
    auto const confirmed = Dialog::confirm_close(reason);
    if (!confirmed) {
        return confirmed;
    }
    settings.tie_spacing = tie_spacing_options.value_at(tie_spacing_choice);
    return confirmed;
}

bool SegmentSettingsDialog::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* event) {
    if (event->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::pressed)) {
        if (!source->has_identifier("autosupports.button")) {
            return false;
        }
        edit_support_options();
        return true;
    }
    if (event->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::boolean_value_changed)) {
        return false;
    }
    for (auto const* identifier : {"railscolor.checkbox", "crosstiescolor.checkbox", "mainspinecolor.checkbox", "handrailscolor.checkbox",
                                   "catwalkscolor.checkbox", "spinecolorscheme.checkbox", "hide.checkbox", "leftcatwalk.checkbox",
                                   "rightcatwalk.checkbox"}) {
        if (source->has_identifier(identifier)) {
            update_color_controls();
            return true;
        }
    }
    return false;
}

void SegmentSettingsDialog::edit_support_options() {
    auto* const supports_dialog = new WoodenSupportsGeneratorLocalDialog();
    engine::IntrusivePointer<WoodenSupportsGeneratorLocalDialog> const release_on_exit{supports_dialog};
    supports_dialog->wooden_support_flags = settings.wooden_support_flags;
    if (support_options != nullptr) {
        supports_dialog->options = *support_options;
    }
    if (supports_dialog->run_modal() == engine::gui::DialogResult::accepted) {
        settings.wooden_support_flags = supports_dialog->wooden_support_flags;
    }
}

void SegmentSettingsDialog::help_requested() {
    HelpBrowser::open_page("pages/stylesettings.html");
}
}
