#include "nolimits/editor_support_panels.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/change_support_properties_command.hpp"
#include "nolimits/editor_panel_guards.hpp"
#include "nolimits/editor_track_panels.hpp"
#include "nolimits/main.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/rail_connector_size_option.hpp"
#include "nolimits/rail_connector_size_options.hpp"
#include "nolimits/unit_system.hpp"
#include "nolimits/wooden_supports_generator_dialog.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
constexpr std::array<char const*, 33> BEAM_TYPE_TEXTS = {
    "Pipe 8\" (O.D.=8.625\")", "Pipe 10\" (O.D.=10.750\")", "Pipe 12\" (O.D.=12.750\")", "Pipe 16\"", "Pipe 20\"", "Pipe 24\"",
    "Pipe 30\"", "Pipe 36\"", "Pipe 42\"", "Pipe 48\"", "Custom Pipe", "Box Beam 3\"x3\"", "Box Beam 6\"x6\"", "Box Beam 12\"x12\"",
    "Custom Box Beam", "Looping Box Beam", "L Beam 3\"x3\"", "L Beam 6\"x6\"", "Custom L Beam", "I/H Beam 6\"x6\"", "Custom I/H Beam",
    "C Beam 6\"x6\"", "C Beam 3.5\"x10\"", "Custom C Beam", "Wooden Chord Beam (3\"x6\")", "Wooden Handrail Beam (2\"x6\")",
    "Wooden Ledger Beam (4\"x12\")", "Wooden Post Beam (6\"x4\")", "Wooden Ribbon Beam (2\"x6\")", "Custom Wooden Beam",
    "Standard Wooden Catwalk", "Custom Wooden Catwalk", "Custom Steel Cable"};
constexpr std::array<char const*, 5> BEAM_LOD_PRIORITY_TEXTS = {"Highest", "High", "Medium", "Low", "Lowest"};
constexpr std::uint32_t beam_type_changes = 0x7;
constexpr auto BEAM_SIZE_LOW_LIMIT = 0.01f;
constexpr auto BEAM_SIZE_HIGH_LIMIT = 2.0f;
constexpr auto LENGTH_LOW_LIMIT = -2.0f;
constexpr auto LENGTH_HIGH_LIMIT = 2.0f;
constexpr std::uint64_t kept_beam_size_types = 0x1a094c400;
constexpr std::uint32_t BEAM_TYPE_COUNT = 0x21;

struct BeamTypePreset {
    BeamType type;
    float width;
    float height;
};

constexpr std::array<BeamTypePreset, BEAM_TYPE_COUNT> BEAM_TYPE_PRESETS = {{
    {.type = BeamType::pipe, .width = 0.219075f, .height = 0.0f},
    {.type = BeamType::pipe, .width = 0.27305f, .height = 0.0f},
    {.type = BeamType::pipe, .width = 0.32385f, .height = 0.0f},
    {.type = BeamType::pipe, .width = 0.4064f, .height = 0.0f},
    {.type = BeamType::pipe, .width = 0.508f, .height = 0.0f},
    {.type = BeamType::pipe, .width = 0.6096f, .height = 0.0f},
    {.type = BeamType::pipe, .width = 0.762f, .height = 0.0f},
    {.type = BeamType::pipe, .width = 0.9144f, .height = 0.0f},
    {.type = BeamType::pipe, .width = 1.0668f, .height = 0.0f},
    {.type = BeamType::pipe, .width = 1.2192f, .height = 0.0f},
    {.type = BeamType::pipe, .width = 0.0f, .height = 0.0f},
    {.type = BeamType::box_beam, .width = 0.0762f, .height = 0.0762f},
    {.type = BeamType::box_beam, .width = 0.1524f, .height = 0.1524f},
    {.type = BeamType::box_beam, .width = 0.3048f, .height = 0.3048f},
    {.type = BeamType::box_beam, .width = 0.0f, .height = 0.0f},
    {.type = BeamType::looping_box_beam, .width = 0.0f, .height = 0.0f},
    {.type = BeamType::l_beam, .width = 0.0762f, .height = 0.0762f},
    {.type = BeamType::l_beam, .width = 0.1524f, .height = 0.1524f},
    {.type = BeamType::l_beam, .width = 0.0f, .height = 0.0f},
    {.type = BeamType::i_beam, .width = 0.1524f, .height = 0.1524f},
    {.type = BeamType::i_beam, .width = 0.0f, .height = 0.0f},
    {.type = BeamType::c_beam, .width = 0.1524f, .height = 0.1524f},
    {.type = BeamType::c_beam, .width = 0.0889f, .height = 0.254f},
    {.type = BeamType::c_beam, .width = 0.0f, .height = 0.0f},
    {.type = BeamType::wooden_beam, .width = 0.0635f, .height = 0.13335f},
    {.type = BeamType::wooden_beam, .width = 0.14335f, .height = 0.0381f},
    {.type = BeamType::wooden_beam, .width = 0.0889f, .height = 0.28575f},
    {.type = BeamType::wooden_beam, .width = 0.13335f, .height = 0.0889f},
    {.type = BeamType::wooden_beam, .width = 0.0381f, .height = 0.13335f},
    {.type = BeamType::wooden_beam, .width = 0.0f, .height = 0.0f},
    {.type = BeamType::wooden_catwalk, .width = 0.7f, .height = 0.7f},
    {.type = BeamType::wooden_catwalk, .width = 0.0f, .height = 0.0f},
    {.type = BeamType::steel_cable, .width = 0.0f, .height = 0.0f},
}};

constexpr std::array<std::uint32_t, 3> PARAMETER_CHANGE_FLAG_TABLE = {0x1000000, 0x2000000, 0x4000000};

using EventHandler = bool (Editor::*)(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data);

}

template <typename Entry>
void Editor::fill_combo(engine::gui::Window* window, char const* identifier, std::vector<Entry> const& entries) {
    auto combo = window->find_combo_box_view(identifier);
    if (combo.get() == nullptr) {
        return;
    }
    combo->clear_items(false);
    for (auto const& entry : entries) {
        combo->add_item(entry.name.c_str(), false);
    }
    combo->refresh_items();
}

namespace {

void fill_texts(engine::gui::ComboBoxView* combo, std::span<char const* const> texts) {
    combo->clear_items(false);
    for (auto const* text : texts) {
        combo->add_item(text, false);
    }
    combo->refresh_items();
}

void fill_names(engine::gui::ComboBoxView* combo, std::vector<EditorProfileEntry> const& entries) {
    combo->clear_items(false);
    for (auto const& entry : entries) {
        combo->add_item(entry.name.c_str(), false);
    }
    combo->refresh_items();
}

}

PickChangeFlags support_parameter_change_flags(std::int32_t index) {
    PickChangeFlags result;
    if (static_cast<std::uint32_t>(index) <= 2) {
        result.flags = PARAMETER_CHANGE_FLAG_TABLE[static_cast<std::size_t>(index)];
    }
    return result;
}

void Editor::fill_color_source_combo(engine::gui::Window* window, char const* identifier) {
    fill_combo(window, identifier, profile_lists.color_sources);
}

engine::gui::Window* Editor::obtain_support_settings_panel() {
    if (panel_windows[SUPPORT_SETTINGS_PANEL_INDEX] != nullptr) {
        return panel_windows[SUPPORT_SETTINGS_PANEL_INDEX].get();
    }
    FlagGuard guard(filling_support_panels);
    auto* const callback = create_event_callback(&Editor::handle_support_settings_panel_event);
    engine::IntrusivePointer<engine::RefObject> callback_reference(callback);
    {
        engine::FilePath const path("base:data/gui/editor/supports/supportspanel.xml");
        auto loaded = engine::gui::load_window_file(path, callback, nullptr);
        panel_windows[SUPPORT_SETTINGS_PANEL_INDEX] = std::move(loaded);
    }
    auto* const window = panel_windows[SUPPORT_SETTINGS_PANEL_INDEX].get();
    auto const& settings = support_settings;
    window->set_focuses_default_view(false);
    window->set_view_boolean("customcolor.checkbox", settings.color_mode == 0);
    window->set_view_color("color.colorfield", static_cast<std::uint32_t>(settings.color));
    window->set_view_numeric("beamsizeparam1.textfield", current_length_to_unit(static_cast<double>(settings.beam_size.x)));
    window->set_view_numeric("beamsizeparam2.textfield", current_length_to_unit(static_cast<double>(settings.beam_size.y)));
    window->set_view_numeric("rotation.textfield", static_cast<double>(settings.footer_rotation_degrees));
    window->set_view_numeric("footerheight.textfield", current_length_to_unit(static_cast<double>(settings.footer_height_offset)));
    window->set_view_text("beamsizeparam1unit.label", current_length_unit_name());
    window->set_view_text("beamsizeparam2unit.label", current_length_unit_name());
    window->set_view_text("footerheightunit.label", current_length_unit_name());
    window->set_view_text("railconnectorsizeunit.label", current_length_unit_name());
    window->set_view_text("beamextralen1unit.label", current_length_unit_name());
    window->set_view_text("beamextralen2unit.label", current_length_unit_name());
    window->set_view_text("beamoffset1unit.label", current_length_unit_name());
    window->set_view_text("beamoffset2unit.label", current_length_unit_name());
    window->set_view_text("beamoffset3unit.label", current_length_unit_name());
    window->set_view_numeric("beamextralen1.textfield", current_length_to_unit(static_cast<double>(settings.start_extension)));
    window->set_view_numeric("beamextralen2.textfield", current_length_to_unit(static_cast<double>(settings.end_extension)));
    window->set_view_numeric("beamoffset1.textfield", current_length_to_unit(static_cast<double>(settings.beam_offset)));
    window->set_view_numeric("beamoffset2.textfield", current_length_to_unit(static_cast<double>(settings.start_height_offset)));
    window->set_view_numeric("beamoffset3.textfield", current_length_to_unit(static_cast<double>(settings.end_height_offset)));
    auto combo = window->find_combo_box_view("beamtype.combobox");
    if (combo.get() != nullptr) {
        fill_texts(combo.get(), BEAM_TYPE_TEXTS);
    }
    combo = window->find_combo_box_view("beamlodpriority.combobox");
    if (combo.get() != nullptr) {
        fill_texts(combo.get(), BEAM_LOD_PRIORITY_TEXTS);
    }
    fill_color_source_combo(window, "colormode.combobox");
    fill_combo(window, "beamnodetype.combobox", profile_lists.beam_node_types);
    fill_combo(window, "railconnectorstyle.combobox", profile_lists.support_layouts);
    combo = window->find_combo_box_view("footerconnectionstyle.combobox");
    if (combo.get() != nullptr) {
        fill_names(combo.get(), profile_lists.beam_styles);
    }
    combo = window->find_combo_box_view("footerbasestyle.combobox");
    if (combo.get() != nullptr) {
        fill_names(combo.get(), profile_lists.beam_profiles);
    }
    update_rail_connector_size_combo();
    return panel_windows[SUPPORT_SETTINGS_PANEL_INDEX].get();
}

void Editor::show_support_settings_panel(bool toggles) {
    show_support_panel(toggles, SUPPORT_SETTINGS_PANEL_INDEX, &Editor::filling_support_settings_panel, &Editor::obtain_support_settings_panel);
}

bool Editor::handle_support_settings_panel_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    auto* const editor = this;
    if (input_blocked()) {
        return false;
    }
    auto result = false;
    auto& settings = editor->support_settings;
    auto const guarded = [&] { return editor->filling_support_settings_panel; };
    auto const apply = [&](std::uint32_t changes, bool changes_rail_connector_type, bool changes_rail_connector_size) {
        PickChangeFlags const flags{changes};
        editor->apply_support_settings(&flags, changes_rail_connector_type, changes_rail_connector_size);
    };
    auto const apply_and_refresh = [&](std::uint32_t changes) {
        apply(changes, false, false);
        editor->refresh_menu_pending = true;
    };
    auto const show_number = [&](char const* identifier, double value) {
        FlagGuard guard(editor->filling_support_settings_panel);
        editor->panel_windows[SUPPORT_SETTINGS_PANEL_INDEX]->set_view_numeric(identifier, current_length_to_unit(value));
    };
    auto const checkbox = [&](bool& setting, std::uint32_t changes) {
        result = true;
        if (guarded()) {
            return;
        }
        setting = data->argument != 0;
        apply_and_refresh(changes);
    };
    auto const text_value = [&](char const* identifier, float& setting, std::uint32_t changes, bool limited_to_beam_size) {
        if (guarded()) {
            result = true;
            return;
        }
        setting = static_cast<float>(unit_system().get()->length_from_unit(engine::gui::object_event_number(data)));
        auto const value = setting;
        if (limited_to_beam_size) {
            if (value < BEAM_SIZE_LOW_LIMIT || value > BEAM_SIZE_HIGH_LIMIT) {
                setting = value > BEAM_SIZE_LOW_LIMIT ? std::fmin(value, BEAM_SIZE_HIGH_LIMIT) : BEAM_SIZE_LOW_LIMIT;
                show_number(identifier, static_cast<double>(setting));
            }
        } else if (LENGTH_LOW_LIMIT > value || LENGTH_HIGH_LIMIT < value) {
            auto const upper = LENGTH_HIGH_LIMIT > value ? value : LENGTH_HIGH_LIMIT;
            setting = LENGTH_LOW_LIMIT < value ? upper : LENGTH_LOW_LIMIT;
            show_number(identifier, static_cast<double>(setting));
        }
        apply_and_refresh(changes);
        result = true;
    };
    if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::pressed)) {
        if (source->has_identifier("gui.help")) {
            HelpBrowser::open_page("pages/supportspanel.html");
            result = true;
        } else if (source->has_identifier("copy.button")) {
            editor->copy_support_settings();
            result = true;
        } else if (source->has_identifier("paste.button")) {
            apply(0x00fffbff, false, false);
            result = true;
        }
    } else if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::boolean_value_changed)) {
        if (source->has_identifier("dimtunnel.checkbox")) {
            checkbox(settings.dims_tunnel, support_property_change::DIMS_TUNNEL);
        } else if (source->has_identifier("nostartcap.checkbox")) {
            checkbox(settings.no_start_cap, support_property_change::NO_START_CAP);
        } else if (source->has_identifier("noendcap.checkbox")) {
            checkbox(settings.no_end_cap, support_property_change::NO_END_CAP);
        } else if (source->has_identifier("nocapsforlods.checkbox")) {
            checkbox(settings.no_caps_for_lods, support_property_change::NO_CAPS_FOR_LODS);
        } else if (source->has_identifier("displayscrews.checkbox")) {
            checkbox(settings.display_screws, support_property_change::DISPLAY_SCREWS);
        }
    } else if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::integer_value_changed)) {
        auto const selected = data->argument;
        if (source->has_identifier("beamtype.combobox")) {
            result = true;
            if (!guarded()) {
                auto const saved_size = settings.beam_size;
                settings.keeps_beam_size = false;
                settings.beam_size = {.x = 0.0f, .y = 0.0f};
                auto selected_type = BeamType::none;
                auto first_size = 0.0f;
                if (static_cast<std::uint32_t>(selected) < BEAM_TYPE_COUNT) {
                    auto const& preset = BEAM_TYPE_PRESETS[static_cast<std::size_t>(selected)];
                    if (((kept_beam_size_types >> static_cast<std::uint32_t>(selected)) & 1) != 0) {
                        settings.keeps_beam_size = true;
                        settings.beam_size = saved_size;
                        first_size = saved_size.x;
                    } else {
                        settings.beam_size.x = preset.width;
                        first_size = preset.width;
                        settings.beam_size.y = preset.height;
                    }
                    selected_type = preset.type;
                }
                settings.beam_type = selected_type;
                {
                    FlagGuard guard(editor->filling_support_settings_panel);
                    editor->panel_windows[SUPPORT_SETTINGS_PANEL_INDEX]->set_view_numeric("beamsizeparam1.textfield",
                                                                                          current_length_to_unit(static_cast<double>(first_size)));
                    editor->panel_windows[SUPPORT_SETTINGS_PANEL_INDEX]->set_view_numeric("beamsizeparam2.textfield",
                                                                                          current_length_to_unit(static_cast<double>(settings.beam_size.y)));
                }
                apply_and_refresh(beam_type_changes);
            }
        } else if (source->has_identifier("beamlodpriority.combobox")) {
            result = true;
            if (!guarded()) {
                settings.beam_lod_priority = static_cast<std::uint8_t>(selected);
                apply_and_refresh(support_property_change::beam_lod_priority);
            }
        } else if (source->has_identifier("colormode.combobox")) {
            result = true;
            if (!guarded()) {
                settings.color_mode = profile_entry_value(editor->profile_lists.color_sources, selected);
                apply_and_refresh(0x8);
            }
        } else if (source->has_identifier("railconnectorstyle.combobox")) {
            editor->update_rail_connector_size_combo();
            result = true;
            if (!guarded()) {
                settings.rail_connector_style = support_layout_kind(editor->profile_lists.support_layouts, selected);
                apply(0, true, false);
                editor->refresh_menu_pending = true;
            }
        } else if (source->has_identifier("railconnectorsize.combobox")) {
            result = true;
            if (!guarded()) {
                auto* const panel = editor->panel_windows[SUPPORT_SETTINGS_PANEL_INDEX].get();
                std::int32_t style_index = 0;
                panel->get_view_integer("railconnectorstyle.combobox", &style_index);
                auto const kind = support_layout_kind(editor->profile_lists.support_layouts, style_index);
                double typed_size = 0;
                panel->get_view_numeric("railconnectorsize.textfield", &typed_size);
                typed_size = unit_system().get()->length_from_unit(typed_size);
                RailConnectorSizeOptions size_options;
                size_options.build_rail_connector_size_options(static_cast<std::uint32_t>(kind));
                if (selected < 0 || size_options.options.size() <= static_cast<std::uint32_t>(selected)) {
                    settings.custom_rail_connector_size = 0;
                    settings.rail_connector_size = 0.0;
                } else {
                    auto const& option = size_options.options[static_cast<std::uint32_t>(selected)];
                    settings.custom_rail_connector_size = option.custom_size;
                    settings.rail_connector_size = option.custom_size ? typed_size : option.size;
                }
                show_number("railconnectorsize.textfield", settings.rail_connector_size);
                apply(0, false, true);
                editor->refresh_menu_pending = true;
            }
        } else if (source->has_identifier("footerconnectionstyle.combobox")) {
            result = true;
            if (!guarded()) {
                settings.footer_connection_style = static_cast<FooterConnectionStyle>(profile_entry_value(editor->profile_lists.beam_styles, selected));
                apply_and_refresh(support_property_change::footer_connection_style);
            }
        } else if (source->has_identifier("footerbasestyle.combobox")) {
            result = true;
            if (!guarded()) {
                settings.footer_base_style = static_cast<FooterType>(profile_entry_value(editor->profile_lists.beam_profiles, selected));
                apply_and_refresh(support_property_change::footer_base_style);
            }
        } else if (source->has_identifier("beamrotationmode.radiogroup")) {
            if (!guarded()) {
                settings.absolute_roll = selected != 0;
                apply_and_refresh(support_property_change::ABSOLUTE_ROLL);
            }
        } else if (source->has_identifier("beamnodetype.combobox")) {
            result = true;
            if (!guarded()) {
                settings.beam_node_type = static_cast<BeamNodeType>(profile_entry_value(editor->profile_lists.beam_node_types, selected));
                apply_and_refresh(support_property_change::beam_node_type);
            }
        }
    } else if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::numeric_value_changed)) {
        if (source->has_identifier("beamsizeparam1.textfield")) {
            text_value("beamsizeparam1.textfield", settings.beam_size.x, support_property_change::BEAM_SIZE_X, true);
        } else if (source->has_identifier("beamsizeparam2.textfield")) {
            text_value("beamsizeparam2.textfield", settings.beam_size.y, support_property_change::BEAM_SIZE_Y, true);
        } else if (source->has_identifier("beamextralen1.textfield")) {
            text_value("beamextralen1.textfield", settings.start_extension, support_property_change::START_EXTENSION, false);
        } else if (source->has_identifier("beamextralen2.textfield")) {
            text_value("beamextralen2.textfield", settings.end_extension, support_property_change::END_EXTENSION, false);
        } else if (source->has_identifier("beamoffset1.textfield")) {
            text_value("beamoffset1.textfield", settings.beam_offset, support_property_change::BEAM_OFFSET, false);
        } else if (source->has_identifier("beamoffset2.textfield")) {
            text_value("beamoffset2.textfield", settings.start_height_offset, support_property_change::START_HEIGHT_OFFSET, false);
        } else if (source->has_identifier("beamoffset3.textfield")) {
            text_value("beamoffset3.textfield", settings.end_height_offset, support_property_change::END_HEIGHT_OFFSET, false);
        } else if (source->has_identifier("rotation.textfield")) {
            result = true;
            if (!guarded()) {
                settings.footer_rotation_degrees = static_cast<float>(engine::gui::object_event_number(data));
                apply_and_refresh(support_property_change::FOOTER_ROTATION);
            }
        } else if (source->has_identifier("footerheight.textfield")) {
            result = true;
            if (!guarded()) {
                settings.footer_height_offset = static_cast<float>(unit_system().get()->length_from_unit(engine::gui::object_event_number(data)));
                apply_and_refresh(support_property_change::FOOTER_HEIGHT_OFFSET);
            }
        } else if (source->has_identifier("railconnectorsize.textfield")) {
            result = true;
            if (!guarded()) {
                settings.rail_connector_size = unit_system().get()->length_from_unit(engine::gui::object_event_number(data));
                apply(0, false, true);
                editor->refresh_menu_pending = true;
            }
        } else if (source->has_identifier("beamrotation.textfield")) {
            if (!guarded()) {
                settings.beam_rotation_degrees = static_cast<float>(engine::gui::object_event_number(data));
                apply_and_refresh(support_property_change::BEAM_ROTATION);
            }
        }
    } else if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::foreground_color_changed)) {
        if (source->has_identifier("color.colorfield")) {
            result = true;
            if (!guarded()) {
                settings.color = data->argument;
                apply_and_refresh(0x10);
            }
        }
    }
    editor->refresh_panels();
    return result;
}

}
