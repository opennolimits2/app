#include "nolimits/coaster_properties_dialog.hpp"

#include "engine/allege.hpp"
#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/image_bitmap.hpp"
#include "engine/gui/image_view.hpp"
#include "engine/gui/list_item.hpp"
#include "engine/gui/list_view.hpp"
#include "engine/gui/text_field_view.hpp"
#include "engine/gui/tree_item.hpp"
#include "engine/gui/tree_view.hpp"
#include "engine/job_state.hpp"
#include "engine/text_format.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/coaster_style_embedded_in_ref_object.hpp"
#include "nolimits/individual_car_setup_dialog.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/section.hpp"
#include "nolimits/unit_system.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace nolimits {
namespace {
constexpr auto FOUR_DIMENSIONAL_LABELS = std::to_array<char const*>({"4dangle1.label", "4dangle2.label", "4dangle3.label", "4dangle4.label", "4dangle5.label"});

}

CoasterPropertiesDialog::CoasterPropertiesDialog(CoasterPropertiesDialogData* new_data)
    : data(new_data), shown_friction_model(FrictionModelType::custom), shown_spline_position(HeartlineOffsetSource::custom) {
    auto& models = friction_models.options;
    models.emplace_back().name.assign("Standard Air Drag (Standard)");
    models.back().value = static_cast<std::int32_t>(FrictionModelType::standard_air_drag);
    models.back().is_default = true;
    models.emplace_back().name.assign("Low Air Drag");
    models.back().value = static_cast<std::int32_t>(FrictionModelType::low_air_drag);
    models.back().is_default = false;
    models.emplace_back().name.assign("Custom");
    models.back().value = static_cast<std::int32_t>(FrictionModelType::custom);
    models.back().is_default = false;
    models.emplace_back().name.assign("Linear Drag");
    models.back().value = static_cast<std::int32_t>(FrictionModelType::linear_drag);
    models.back().is_default = false;
    models.emplace_back().name.assign("Per-Bogie Friction");
    models.back().value = static_cast<std::int32_t>(FrictionModelType::per_bogie_friction);
    models.back().is_default = false;
    auto& schemes = spine_color_schemes.options;
    schemes.emplace_back().name.assign("Standard");
    schemes.back().value = 0;
    schemes.back().is_default = true;
    schemes.emplace_back().name.assign("Striped");
    schemes.back().value = 1;
    schemes.back().is_default = false;
    auto& wears = wear_types.options;
    wears.emplace_back().name.assign("$light");
    wears.back().value = 1;
    wears.back().is_default = false;
    wears.emplace_back().name.assign("$middle");
    wears.back().value = 0;
    wears.back().is_default = true;
    wears.emplace_back().name.assign("$heavy");
    wears.back().value = 2;
    wears.back().is_default = false;
    auto& harnesses = harness_sounds.options;
    harnesses.emplace_back().name.assign("Default");
    harnesses.back().value = static_cast<std::uint8_t>(HarnessSound::style);
    harnesses.back().is_default = true;
    harnesses.emplace_back().name.assign("Mechanical");
    harnesses.back().value = static_cast<std::uint8_t>(HarnessSound::mechanical);
    harnesses.back().is_default = false;
    harnesses.emplace_back().name.assign("Hydraulic");
    harnesses.back().value = static_cast<std::uint8_t>(HarnessSound::hydraulic);
    harnesses.back().is_default = false;
    harnesses.emplace_back().name.assign("No Sound");
    harnesses.back().value = static_cast<std::uint8_t>(HarnessSound::none);
    harnesses.back().is_default = false;
    engine::FilePath const layout_path("base:data/gui/editor/coaster/coasterproperties.xml");
    load_path(layout_path, true);
}

void CoasterPropertiesDialog::select_style(std::shared_ptr<CoasterStyle> const& style) {
    auto* const previous = selected_style.get();
    auto* const next = style.get();
    auto defaults_applied = false;
    if (previous != next) {
        if (previous != nullptr) {
            defaults_applied = next->apply_default_colors(&data->style_settings);
        }
        selected_style = style;
    }
    auto* const current = style.get();
    if (current == nullptr) {
        wooden_track = false;
        rmc_track = false;
        shows_no_paint_option = false;
        track_style_path.clear();
    } else {
        auto const* const track_style = current->track_style.get();
        auto const no_paint_metal = track_style->core.no_paint_metal;
        data->style_settings.no_paint_metal = no_paint_metal;
        wooden_track = track_style->core.wooden_track;
        auto const rmc_track_style = track_style->style_id == TrackStyleId::wooden_rmc || track_style->style_id == TrackStyleId::wooden_rmc_launch;
        rmc_track = rmc_track_style;
        four_dimensional_controls = current->style_id == CoasterStyleId::arrow_4d;
        shows_no_paint_option = no_paint_metal;
        track_style_path = track_style->core.no_paint_name.text;
        auto const marker = track_style->core.visible_color_fields;
        auto const shows_rails = (marker & 1) != 0;
        auto const shows_main_spine = (marker & 2) != 0;
        auto const shows_crossties = (marker & 4) != 0;
        auto const& shape = current->train_shape;
        auto const has_chassis = shape.has_chassis_color;
        auto const has_accent = shape.has_accent_color;
        auto const has_second_accent = shape.has_second_accent_color;
        auto const has_wheel = shape.has_wheel_color;
        auto const has_second_wheel = shape.has_second_wheel_color;
        auto const has_floor = shape.has_floor_color;
        auto* const window = this;
        window->set_view_visible("mainspine.colorfield", shows_main_spine);
        window->set_view_visible("mainspinecolor.label", shows_main_spine);
        window->set_view_visible("rails.colorfield", shows_rails);
        window->set_view_visible("railscolor.label", shows_rails);
        window->set_view_visible("crossties.colorfield", shows_crossties);
        window->set_view_visible("crosstiescolor.label", shows_crossties);
        window->set_view_visible("accent.colorfield", has_accent != 0);
        window->set_view_visible("accentcolor.label", has_accent != 0);
        window->set_view_visible("accent2.colorfield", has_second_accent);
        window->set_view_visible("accent2color.label", has_second_accent);
        window->set_view_visible("wheel.colorfield", has_wheel != 0);
        window->set_view_visible("wheelcolor.label", has_wheel != 0);
        window->set_view_visible("wheel2.colorfield", has_second_wheel);
        window->set_view_visible("wheel2color.label", has_second_wheel);
        window->set_view_visible("floor.colorfield", has_floor != 0);
        window->set_view_visible("floorcolor.label", has_floor != 0);
        if (has_floor) {
            window->set_view_text_string("floorcolor.label", &shape.floor_color_title);
        }
        if (has_wheel) {
            window->set_view_text_string("wheelcolor.label", &shape.wheel_color_title);
        }
        if (has_second_wheel) {
            window->set_view_text_string("wheel2color.label", &shape.second_wheel_color_title);
        }
        if (has_accent) {
            window->set_view_text_string("accentcolor.label", &shape.accent_color_title);
        }
        if (has_second_accent) {
            window->set_view_text_string("accent2color.label", &shape.second_accent_color_title);
        }
        window->set_view_visible("chassis.colorfield", has_chassis != 0);
        window->set_view_visible("chassiscolor.label", has_chassis != 0);
        for (auto const* label : FOUR_DIMENSIONAL_LABELS) {
            window->set_view_visible(label, four_dimensional_controls);
        }
        for (auto const* field : std::to_array<char const*>({"4dangle1.textfield", "4dangle2.textfield"})) {
            window->set_view_visible(field, four_dimensional_controls);
        }
    }
    if (!defaults_applied) {
        return;
    }
    for (auto const* identifier : {"car.colorfield", "chassis.colorfield", "seat.colorfield", "harness.colorfield", "bogie.colorfield", "accent.colorfield",
                                   "accent2.colorfield", "wheel.colorfield", "floor.colorfield", "nopaint.checkbox"}) {
        transfer_data(false, identifier);
    }
}

namespace {
constexpr std::int32_t MAXIMUM_TRAIN_COUNT = 0x20;
constexpr std::int32_t MAXIMUM_CAR_COUNT = 0x20;
constexpr std::int32_t MAXIMUM_STYLE_OPTION_COUNT = 6;
constexpr std::size_t style_option_total = 6;
constexpr std::size_t SPINE_SCHEME_COUNT = 8;
constexpr std::int32_t OPTION_NAME_BUFFER_SIZE = 0x100;

constexpr std::int32_t UNIT_TEXT_PRECISION = 3;
constexpr std::int32_t UNIT_TEXT_SIZE = 0x400;
constexpr auto FOUR_DIMENSIONAL_LIMIT = 270.0;

using FormatBuffer = std::array<char, 0x400>;

}

void CoasterPropertiesDialog::show_unit_label(engine::gui::DataExchange* exchange, char const* name, UnitQuantity quantity, UnitSystem* units,
                                                double value) {
    FormatBuffer buffer;
    if (quantity == UnitQuantity::length) {
        units->format_length(value, UNIT_TEXT_PRECISION, UNIT_TEXT_SIZE, buffer.data());
    } else {
        units->format_speed(value, UNIT_TEXT_PRECISION, UNIT_TEXT_SIZE, buffer.data());
    }
    buffer[buffer.size() - 1] = 0;
    std::string const measured(buffer.data());
    std::string text;
    engine::format_text(text, "%s", measured.c_str());
    exchange->set_label_text(name, text.c_str());
}

void CoasterPropertiesDialog::show_g_force_label(engine::gui::DataExchange* exchange, char const* name, double value) {
    std::string text;
    engine::format_text(text, "%.3f %s", value, "g");
    exchange->set_label_text(name, text.c_str());
}

double CoasterPropertiesDialog::four_dimensional_minimum() {
    return -FOUR_DIMENSIONAL_LIMIT;
}

double CoasterPropertiesDialog::four_dimensional_maximum() {
    return FOUR_DIMENSIONAL_LIMIT;
}

double CoasterPropertiesDialog::lower_four_dimensional_bound(double center) {
    return center + -FOUR_DIMENSIONAL_LIMIT;
}

double CoasterPropertiesDialog::upper_four_dimensional_bound(double center) {
    return center + FOUR_DIMENSIONAL_LIMIT;
}

bool CoasterPropertiesDialog::has_zero_car_in(std::shared_ptr<CoasterStyle> const& coaster_style) {
    return coaster_style != nullptr && coaster_style->train_shape.has_zero_car;
}

std::int32_t CoasterPropertiesDialog::first_car_index(std::shared_ptr<CoasterStyle> const& coaster_style) {
    return coaster_style == nullptr || !coaster_style->train_shape.has_zero_car ? 1 : 0;
}

TrainSlot& CoasterPropertiesDialog::train_slot(std::int32_t train) const {
    return data->train_setup.trains.data()[train];
}

bool CoasterPropertiesDialog::style_selection_matches(engine::RefObject* object) const {
    if (object == nullptr) {
        return false;
    }
    auto* const holder = dynamic_cast<CoasterStyleEmbeddedInRefObject*>(object);
    if (holder == nullptr) {
        return false;
    }
    return holder->style.get() == selected_style.get();
}

void CoasterPropertiesDialog::fill_spine_color_schemes() {
    if (selected_style == nullptr) {
        return;
    }
    auto combo = find_combo_box_view("spinecolorscheme.combobox");
    std::int32_t count = 1;
    if (combo.get() != nullptr) {
        combo->clear_items(false);
        auto const& core = selected_style->track_style->core;
        std::size_t index = 0;
        for (; index != SPINE_SCHEME_COUNT; ++index) {
            auto const* const name = core.spine_color_scheme_name(static_cast<std::uint32_t>(index));
            if (name == nullptr) {
                if (index == 0) {
                    combo->add_item("Standard", false);
                    count = 1;
                } else {
                    count = static_cast<std::int32_t>(index);
                }
                break;
            }
            combo->add_item(name, false);
        }
        if (index == SPINE_SCHEME_COUNT) {
            count = static_cast<std::int32_t>(SPINE_SCHEME_COUNT);
        }
        combo->refresh_items();
    }
    auto& settings = data->style_settings;
    auto const limited = std::min(settings.spine_color_scheme, count - 1);
    settings.spine_color_scheme = settings.spine_color_scheme > 0 ? limited : 0;
    transfer_data(false, "spinecolorscheme.combobox");
}

void CoasterPropertiesDialog::fill_wear_and_rail_types() {
    auto wear = find_combo_box_view("worntype.combobox");
    if (wear.get() != nullptr) {
        auto const previous = wear->selected_index;
        wear->clear_items(false);
        for (auto const& option : wear_types.options) {
            char const* display_name = nullptr;
            if (option.name == "$light") {
                display_name = wooden_track ? "Light Worn" : "New";
            } else if (option.name == "$middle") {
                display_name = wooden_track ? "Middle Worn" : "Worn";
            } else if (option.name == "$heavy") {
                display_name = wooden_track ? "Heavy Worn" : "Rusted";
            } else {
                engine::Tools::intern_error(("unknown display name: " + option.name).c_str());
            }
            wear->add_item(display_name, false);
        }
        if (previous != -1) {
            auto const count = static_cast<std::int32_t>(wear->list->items.size());
            wear->select_item(previous < count ? previous : 0, false);
        }
        wear->refresh_items();
    }
    auto rail = find_combo_box_view("railtype.combobox");
    wear.reset();
    if (rail.get() != nullptr) {
        auto const previous = rail->selected_index;
        rail->clear_items(false);
        rail->add_item("Standard", false);
        if (wooden_track || rmc_track) {
            rail->add_item("Standard", false);
        } else {
            rail->add_item("Striped", false);
        }
        if (previous != -1) {
            auto const count = static_cast<std::int32_t>(rail->list->items.size());
            rail->select_item(previous < count ? previous : 0, false);
        }
        rail->refresh_items();
        auto const enabled = !rmc_track && !wooden_track;
        rail->set_enabled(enabled);
    }
    set_view_visible("nopaint.checkbox", shows_no_paint_option);
    if (shows_no_paint_option) {
        set_view_text_string("nopaint.checkbox", &track_style_path);
    }
}

void CoasterPropertiesDialog::update_color_setup_buttons() {
    auto const first_car = first_car_index(selected_style);
    auto* const window = this;
    auto const hide_all = [&] {
        window->set_view_enabled("indtrainsetup.button", false);
        window->set_view_text("indtrainsetup.button", "Color Setup");
        window->set_view_enabled("indcarsetup.button", false);
        window->set_view_text("indcarsetup.button", "Color Setup");
        window->set_view_visible("indcolorsetup.label", false);
    };
    if (selected_train < 0) {
        hide_all();
        return;
    }
    auto& train_setup = data->train_setup;
    if (static_cast<std::uint32_t>(selected_train) >= train_setup.train_count) {
        hide_all();
        return;
    }
    if (selected_car < first_car || selected_car > train_setup.cars_per_train) {
        hide_all();
        return;
    }
    auto& slot = train_slot(selected_train);
    auto& car = slot.cars[static_cast<std::size_t>(selected_car)];
    bool train_marked = false;
    if (slot.train_setup.colors.enabled_colors != 0) {
        train_marked = true;
    } else {
        train_marked = !slot.train_setup.entries.empty();
    }
    if (car.colors.enabled_colors != 0) {
        window->set_view_visible("indcolorsetup.label", true);
        window->set_view_text("indtrainsetup.button", train_marked ? "Color Setup*" : "Color Setup");
        window->set_view_text("indcarsetup.button", "Color Setup*");
        return;
    }
    auto const car_marked = !car.entries.empty();
    window->set_view_visible("indcolorsetup.label", train_marked || car_marked);
    window->set_view_text("indtrainsetup.button", train_marked ? "Color Setup*" : "Color Setup");
    window->set_view_text("indcarsetup.button", car_marked ? "Color Setup*" : "Color Setup");
}

void CoasterPropertiesDialog::update_spline_position_offsets() {
    std::int32_t position = 0;
    if (!get_view_integer("splinepostype.combobox", &position)) {
        return;
    }
    auto const source = static_cast<HeartlineOffsetSource>(position);
    auto const custom = source == HeartlineOffsetSource::custom;
    auto const shown_source = custom ? shown_spline_position : source;
    if (selected_style != nullptr && shown_source != HeartlineOffsetSource::custom) {
        auto const offset = NLCoaster::heartline_offset(selected_style.get(), shown_source, {});
        set_view_numeric("coroffsetx.textfield", current_length_to_unit(offset.x));
        set_view_numeric("coroffsety.textfield", current_length_to_unit(offset.y));
    }
    shown_spline_position = source;
    set_view_enabled("coroffsetx.textfield", custom);
    set_view_enabled("coroffsety.textfield", custom);
}

void CoasterPropertiesDialog::update_entity_name() {
    std::string name;
    get_view_string("name.textfield", &name);
    if (!name.empty()) {
        name = "Entity-Name will be 'coaster/" + name + "'";
    }
    set_view_text_string("entityname.label", &name);
}

FrictionModelType CoasterPropertiesDialog::selected_friction_model() const {
    std::int32_t selection = -1;
    if (!get_view_integer("frictionmodel.combobox", &selection)) {
        return FrictionModelType::standard_air_drag;
    }
    return static_cast<FrictionModelType>(friction_models.value_at(selection));
}

void CoasterPropertiesDialog::update_friction_controls() {
    auto const model = selected_friction_model();
    auto const custom = model == FrictionModelType::custom;
    auto const per_bogie = model == FrictionModelType::per_bogie_friction;
    auto has_linear_term = false;
    if (selected_style != nullptr) {
        auto const terms = friction_terms(*selected_style, model, data->custom_friction);
        has_linear_term = terms.linear_term.has_value();
        if (!custom) {
            set_view_numeric("rollingresistance.textfield", terms.rolling_resistance);
            set_view_numeric("linearterm.textfield", terms.linear_term.value_or(0.0));
            set_view_numeric("airdrag.textfield", terms.air_drag);
        } else if (shown_friction_model != FrictionModelType::custom) {
            auto const previous_terms = friction_terms(*selected_style, shown_friction_model, data->custom_friction);
            auto const start = custom_friction_start(previous_terms, shown_friction_model, data->friction_bogie_count);
            set_view_numeric("rollingresistance.textfield", start[0]);
            set_view_numeric("airdrag.textfield", start[1]);
        }
    }
    shown_friction_model = model;
    set_view_enabled("rollingresistance.textfield", custom);
    set_view_enabled("linearterm.textfield", false);
    set_view_enabled("airdrag.textfield", custom);
    set_view_text("rollingresistanceunit.label", per_bogie ? "m/s\302\262" : "1");
    set_view_visible("linearterm.textfield", has_linear_term);
    set_view_visible("linearterm.label", has_linear_term);
    set_view_visible("lineartermunit.label", has_linear_term);
}

void CoasterPropertiesDialog::update_four_dimensional_range() {
    auto const center = data->four_dimensional[0];
    auto const lower = lower_four_dimensional_bound(center);
    auto const upper = upper_four_dimensional_bound(center);
    auto const* const lower_sign = lower < 0.0 ? "-" : lower > 0.0 ? "+" : "";
    auto const* const upper_sign = upper < 0.0 ? "-" : upper > 0.0 ? "+" : "";
    std::string text;
    engine::format_text(text, "Range: %s%g\302\260 .. %s%g\302\260", lower_sign, std::fabs(lower), upper_sign, std::fabs(upper));
    set_view_text_string("4dangle5.label", &text);
}

void CoasterPropertiesDialog::update_controls() {
    fill_wear_and_rail_types();
    auto& settings = data->style_settings;
    friction_choice = friction_models.index_from_value(friction_models.mapped_value(data->friction_model_type));
    wear_choice = wear_types.index_from_value(wear_types.mapped_value(static_cast<std::uint8_t>(settings.wear_type)));
    rail_choice = spine_color_schemes.index_from_value(spine_color_schemes.mapped_value(settings.rail_type));
    harness_choice = harness_sounds.index_from_value(harness_sounds.mapped_value(static_cast<std::uint8_t>(data->harness_sound)));
    {
        auto combo = find_combo_box_view("operationmode.combobox");
        if (combo.get() != nullptr) {
            combo->clear_items(false);
            combo->add_item("Closed Circuit (Standard)", false);
            combo->add_item("Shuttle Mode", false);
            combo->add_item("Scripted Block System", false);
            combo->refresh_items();
        }
    }
    {
        auto combo = find_combo_box_view("frictionmodel.combobox");
        if (combo.get() != nullptr) {
            combo->clear_items(false);
            for (auto const& option : friction_models.options) {
                combo->add_item(option.name.c_str(), false);
            }
            combo->refresh_items();
        }
    }
    {
        auto combo = find_combo_box_view("harnesstype.combobox");
        if (combo.get() != nullptr) {
            combo->clear_items(false);
            for (auto const& option : harness_sounds.options) {
                combo->add_item(option.name.c_str(), false);
            }
            combo->refresh_items();
        }
    }
    {
        auto combo = find_combo_box_view("splinepostype.combobox");
        if (combo.get() != nullptr) {
            combo->clear_items(false);
            combo->add_item("Center of Rails", false);
            combo->add_item("Heartline of Coaster Style", false);
            combo->add_item("Custom", false);
            combo->refresh_items();
        }
    }
    set_view_enabled("carspertrain.textfield", !data->style_fixes_car_count);
    set_view_enabled("carspertrain.spinbutton", !data->style_fixes_car_count);
    Dialog::update_controls();
    {
        auto field = find_text_field_view("numtrains.textfield");
        if (field.get() != nullptr) {
            field->set_integer_range(0, MAXIMUM_TRAIN_COUNT);
        }
    }
    {
        auto field = find_text_field_view("carspertrain.textfield");
        if (field.get() != nullptr) {
            field->set_integer_range(1, MAXIMUM_CAR_COUNT);
        }
    }
    {
        auto field = find_text_field_view("4dangle1.textfield");
        if (field.get() != nullptr) {
            field->set_number_range(four_dimensional_minimum(), four_dimensional_maximum());
        }
    }
    auto& train_setup = data->train_setup;
    if (train_setup.train_count != 0 && train_setup.cars_per_train != 0) {
        selected_train = 0;
        selected_car = has_zero_car_in(selected_style) ? 0 : 1;
    } else {
        selected_train = -1;
        selected_car = -1;
    }
    for (std::size_t train = 0; train != static_cast<std::size_t>(MAXIMUM_TRAIN_COUNT); ++train) {
        auto& slot = data->train_setup.trains[train];
        if (train >= data->train_setup.train_count) {
            slot.reset();
            continue;
        }
        if (!has_zero_car_in(selected_style)) {
            slot.cars[0].clear_entries();
            slot.cars[0].colors = {};
        }
        auto const cars_per_train = data->train_setup.cars_per_train;
        if (cars_per_train > 0x1f) {
            continue;
        }
        for (auto car = static_cast<std::size_t>(cars_per_train); car != static_cast<std::size_t>(MAXIMUM_CAR_COUNT); ++car) {
            slot.cars[car + 1].clear_entries();
            slot.cars[car + 1].colors = {};
        }
    }
    {
        auto combo = find_combo_box_view("indtrainstartblock.combobox");
        if (combo.get() != nullptr) {
            combo->clear_items(false);
            combo->add_item("<Automatic>", false);
            std::vector<std::string> names;
            names.reserve(sections.size());
            for (auto* const section : sections) {
                auto const& name = section->section_settings()->name();
                if (!name.empty()) {
                    names.push_back(name);
                }
            }
            std::sort(names.begin(), names.end());
            for (auto const& name : names) {
                combo->add_item(name.c_str(), false);
            }
            combo->refresh_items();
        }
    }
    if (selected_style != nullptr) {
        auto tree = find_tree_view("styles.tree");
        if (tree.get() != nullptr) {
            auto item = tree->find_item([this](engine::RefObject* object) { return style_selection_matches(object); });
            if (item.get() != nullptr) {
                auto root = tree->root_item();
                root->deselect();
                item->selected = 1;
                tree->refresh_layout();
            }
        }
    }
    train_choices_ready = true;
    individual_controls_ready = true;
    car_choices_ready = true;
    handle_style_selection();
    update_color_setup_buttons();
    {
        auto path = park_file_path();
        data->script_collection.fill_script_list(this, path, -1, true);
    }
    update_entity_name();
    update_friction_controls();
    update_four_dimensional_range();
}

bool CoasterPropertiesDialog::confirm_close(engine::gui::DialogResult reason) {
    auto const confirmed = Dialog::confirm_close(reason);
    if (!confirmed) {
        return confirmed;
    }
    train_choices_ready = false;
    individual_controls_ready = false;
    car_choices_ready = false;
    auto& settings = data->style_settings;
    data->friction_model_type = friction_models.value_at(friction_choice);
    auto const wear_value = wear_types.value_at(wear_choice);
    auto const scheme_value = spine_color_schemes.value_at(rail_choice);
    settings.wear_type = static_cast<WearType>(wear_value);
    settings.rail_type = static_cast<std::uint8_t>(scheme_value);
    data->harness_sound = static_cast<HarnessSound>(harness_sounds.value_at(harness_choice));
    auto const minimum = four_dimensional_minimum();
    auto const maximum = four_dimensional_maximum();
    auto const center = data->four_dimensional[0];
    auto center_limited = center < maximum ? center : maximum;
    center_limited = center > minimum ? center_limited : minimum;
    data->four_dimensional[0] = center_limited;
    auto const spread = data->four_dimensional[1];
    auto const lower = lower_four_dimensional_bound(data->four_dimensional[0]);
    auto const upper = upper_four_dimensional_bound(data->four_dimensional[0]);
    auto spread_limited = spread < upper ? spread : upper;
    spread_limited = spread > lower ? spread_limited : lower;
    data->four_dimensional[1] = spread_limited;
    auto& strings = data->style_option_names;
    strings.clear();
    if (selected_style == nullptr) {
        return confirmed;
    }
    for (std::uint32_t index = 0; index != style_option_total; ++index) {
        std::string name;
        std::string text;
        if (!selected_style->option_texts(index, &name, &text)) {
            continue;
        }
        std::array<char, OPTION_NAME_BUFFER_SIZE> identifier;
        std::snprintf(identifier.data(), identifier.size(), "styleoption%d.checkbox", static_cast<std::int32_t>(index));
        auto checked = false;
        if (get_view_boolean(identifier.data(), &checked) && checked) {
            strings.push_back(name);
        }
    }
    return confirmed;
}

void CoasterPropertiesDialog::exchange_data(engine::gui::DataExchange* exchange) {
    using namespace engine::gui;
    auto& settings = data->style_settings;
    exchange->validate_with_callback(nullptr, [](void*, engine::gui::View*, std::string*) { return true; }, selected_style.get());
    exchange->string("name.textfield", &data->name, true);
    exchange->validate_string_length_effect("name.textfield", 1, true);
    exchange->string("description.textfield", &data->style_name, false);
    exchange->integer("worntype.combobox", &wear_choice);
    exchange->integer("railtype.combobox", &rail_choice);
    exchange->check_box("nopaint.checkbox", &settings.no_paint);
    exchange->color("wireframe.colorfield", &settings.wireframe_color);
    exchange->color("rails.colorfield", &settings.rail_color);
    exchange->color("crossties.colorfield", &settings.tie_color);
    exchange->color("mainspine.colorfield", &settings.main_color);
    exchange->color("car.colorfield", &settings.car_color);
    exchange->color("chassis.colorfield", &settings.chassis_color);
    exchange->color("accent.colorfield", &settings.accent_color);
    exchange->color("accent2.colorfield", &settings.second_accent_color);
    exchange->color("wheel.colorfield", &settings.nylon_color);
    exchange->color("wheel2.colorfield", &settings.second_wheel_color);
    exchange->color("floor.colorfield", &settings.floor_color);
    exchange->color("seat.colorfield", &settings.seat_color);
    exchange->color("harness.colorfield", &settings.harness_color);
    exchange->color("bogie.colorfield", &settings.gear_color);
    exchange->color("supports.colorfield", &settings.support_color);
    exchange->color("tunnel.colorfield", &settings.tunnel_color);
    exchange->color("handrails.colorfield", &settings.handrails_color);
    exchange->color("catwalk.colorfield", &settings.catwalk_color);
    exchange->integer("spinecolorscheme.combobox", &settings.spine_color_scheme);
    auto* const units = unit_system().get();
    exchange->set_label_text("coroffsetxunit.label", current_length_unit_name());
    exchange->set_label_text("coroffsetyunit.label", current_length_unit_name());
    auto operating_mode = static_cast<std::int32_t>(data->operating_mode);
    exchange->integer("operationmode.combobox", &operating_mode);
    data->operating_mode = static_cast<OperatingMode>(operating_mode);
    exchange->integer("frictionmodel.combobox", &friction_choice);
    exchange->integer("splinepostype.combobox", &data->heartline_offset_source);
    auto displayed_heartline_offset = data->displayed_heartline_offset;
    exchange->double_value("coroffsetx.textfield", &displayed_heartline_offset[0]);
    exchange->double_value("coroffsety.textfield", &displayed_heartline_offset[1]);
    if (static_cast<HeartlineOffsetSource>(data->heartline_offset_source) == HeartlineOffsetSource::custom) {
        data->displayed_heartline_offset = displayed_heartline_offset;
    }
    auto train_count = static_cast<std::int32_t>(data->train_setup.train_count);
    exchange->integer("numtrains.textfield", &train_count);
    auto const limited_train_count = std::min(train_count, MAXIMUM_TRAIN_COUNT);
    data->train_setup.train_count = static_cast<std::uint8_t>(limited_train_count > 0 ? limited_train_count : 0);
    auto cars_per_train = static_cast<std::int32_t>(data->train_setup.cars_per_train);
    exchange->integer("carspertrain.textfield", &cars_per_train);
    auto const limited_cars = std::min(cars_per_train, MAXIMUM_CAR_COUNT);
    data->train_setup.cars_per_train = static_cast<std::uint8_t>(limited_cars > 1 ? limited_cars : 1);
    auto custom_friction = data->custom_friction;
    exchange->double_value("rollingresistance.textfield", &custom_friction[0]);
    exchange->double_value("airdrag.textfield", &custom_friction[1]);
    if (static_cast<FrictionModelType>(friction_models.value_at(friction_choice)) == FrictionModelType::custom) {
        data->custom_friction = custom_friction;
    }
    exchange->double_value("4dangle1.textfield", &data->four_dimensional[0]);
    exchange->double_value("4dangle2.textfield", &data->four_dimensional[1]);
    auto const& summary = data->track_summary;
    show_unit_label(exchange, "highestdrop.label", UnitQuantity::length, units, summary.maximum_drop);
    show_unit_label(exchange, "maxheightdif.label", UnitQuantity::length, units, summary.height_range);
    show_unit_label(exchange, "maxheightoverterrain.label", UnitQuantity::length, units, summary.maximum_clearance);
    show_unit_label(exchange, "maxheight.label", UnitQuantity::length, units, summary.highest_height);
    show_unit_label(exchange, "minheight.label", UnitQuantity::length, units, summary.lowest_height);
    show_unit_label(exchange, "totaltracklength.label", UnitQuantity::length, units, summary.total_section_length);
    show_unit_label(exchange, "withoutstoragelength.label", UnitQuantity::length, units, summary.driven_section_length);
    show_unit_label(exchange, "maxspeed.label", UnitQuantity::speed, units, summary.maximum_speed);
    show_g_force_label(exchange, "maxvertg.label", summary.sample_extents[4]);
    show_g_force_label(exchange, "minvertg.label", summary.sample_extents[1]);
    auto const lateral_first = std::fabs(summary.sample_extents[3]);
    auto const lateral_second = std::fabs(summary.sample_extents[0]);
    show_g_force_label(exchange, "maxlatg.label", lateral_first < lateral_second ? lateral_second : lateral_first);
    exchange->check_box("mutetrainsroll.checkbox", &data->mute_trains_roll);
    exchange->integer("harnesstype.combobox", &harness_choice);
}

void CoasterPropertiesDialog::help_requested() {
    HelpBrowser::open_page("pages/coasterproperties.html");
}

void CoasterPropertiesDialog::edit_script_settings() {
    auto path = park_file_path();
    data->script_collection.edit_selected_script(this, "Park Base", path);
}

void CoasterPropertiesDialog::store_individual_controls() {
    if (!individual_controls_ready) {
        return;
    }
    individual_controls_ready = false;
    update_color_setup_buttons();
    auto const first_car = first_car_index(selected_style);
    auto const train = selected_train;
    auto const enabled_selection = train != -1 && train < data->train_setup.train_count && selected_car >= first_car &&
                                   selected_car <= data->train_setup.cars_per_train;
    if (!enabled_selection) {
        set_view_enabled("indtrainsetup.button", false);
        set_view_enabled("indcarsetup.button", false);
        individual_controls_ready = true;
        return;
    }
    auto& slot = train_slot(train);
    get_view_boolean("indtrainbackwards.checkbox", &slot.backwards);
    get_view_boolean("indtrainremovefromtrack.checkbox", &slot.removed_from_track);
    std::int32_t block_index = 0;
    if (!get_view_integer("indtrainstartblock.combobox", &block_index)) {
        individual_controls_ready = true;
        return;
    }
    std::string chosen;
    if (slot.removed_from_track) {
        block_index = 0;
        set_view_integer("indtrainstartblock.combobox", 0);
    }
    set_view_enabled("indtrainstartblock.combobox", !slot.removed_from_track);
    set_view_enabled("indtrainbackwards.checkbox", !slot.removed_from_track);
    {
        auto combo = find_combo_box_view("indtrainstartblock.combobox");
        if (combo.get() != nullptr && block_index >= 1 && block_index < static_cast<std::int32_t>(combo->list->items.size())) {
            auto item = combo->list->item(block_index);
            chosen = item->text;
        }
    }
    slot.name = chosen;
    for (std::size_t other = 0; other != data->train_setup.train_count; ++other) {
        if (other == static_cast<std::size_t>(static_cast<std::uint32_t>(selected_train))) {
            continue;
        }
        auto& other_slot = data->train_setup.trains[other];
        if (other_slot.name == chosen) {
            other_slot.name.clear();
        }
    }
    individual_controls_ready = true;
}

void CoasterPropertiesDialog::fill_train_and_car_choices() {
    if (!train_choices_ready) {
        return;
    }
    train_choices_ready = false;
    car_choices_ready = false;
    auto const previous_train = selected_train;
    auto const previous_car = selected_car;
    auto train_box = find_combo_box_view("indtrain.combobox");
    if (train_box.get() != nullptr) {
        train_box->clear_items(false);
        auto const train_count = data->train_setup.train_count;
        for (std::int32_t train = 0; train != train_count; ++train) {
            std::string text;
            engine::format_text(text, "Train %d", train + 1);
            train_box->add_item(text.c_str(), false);
        }
        if (selected_train < 0 || selected_train >= train_count) {
            selected_train = train_count == 0 ? -1 : 0;
        }
        train_box->select_item(selected_train, false);
        train_box->refresh_items();
    }
    auto car_box = find_combo_box_view("indcar.combobox");
    train_box.reset();
    if (car_box.get() != nullptr) {
        auto const zero_car = has_zero_car_in(selected_style);
        car_box->clear_items(false);
        std::int32_t cars = 0;
        if (data->train_setup.train_count != 0) {
            cars = data->train_setup.cars_per_train;
            if (zero_car) {
                car_box->add_item("Zero Car", false);
            }
            for (std::int32_t car = 0; car != cars; ++car) {
                std::string text;
                engine::format_text(text, "Car %d", car + 1);
                car_box->add_item(text.c_str(), false);
            }
        }
        auto const first_car = zero_car ? 0 : 1;
        if (!(selected_car >= first_car && selected_car <= cars)) {
            selected_car = cars != 0 ? first_car : -1;
        }
        auto const shifted = selected_car == -1 ? -1 : selected_car - 1;
        car_box->select_item(zero_car ? selected_car : shifted, false);
        car_box->refresh_items();
    }
    for (std::size_t train = data->train_setup.train_count; train != static_cast<std::size_t>(MAXIMUM_TRAIN_COUNT); ++train) {
        data->train_setup.trains[train].reset();
    }
    car_choices_ready = true;
    if (previous_train != selected_train || previous_car != selected_car) {
        load_individual_controls();
    }
    train_choices_ready = true;
}

void CoasterPropertiesDialog::load_individual_controls() {
    if (!car_choices_ready) {
        return;
    }
    individual_controls_ready = false;
    car_choices_ready = false;
    update_color_setup_buttons();
    auto const first_car = first_car_index(selected_style);
    auto const train = selected_train;
    auto const enabled_selection = train >= 0 && static_cast<std::uint32_t>(train) < data->train_setup.train_count && selected_car >= first_car &&
                                   selected_car <= data->train_setup.cars_per_train;
    auto* const window = this;
    if (!enabled_selection) {
        window->set_view_boolean("indtrainbackwards.checkbox", false);
        window->set_view_enabled("indtrainbackwards.checkbox", false);
        window->set_view_boolean("indtrainremovefromtrack.checkbox", false);
        window->set_view_enabled("indtrainremovefromtrack.checkbox", false);
        window->set_view_integer("indtrainstartblock.combobox", 0);
        window->set_view_enabled("indtrainstartblock.combobox", false);
        individual_controls_ready = true;
        car_choices_ready = true;
        return;
    }
    auto& slot = train_slot(train);
    window->set_view_enabled("indtrainbackwards.checkbox", true);
    window->set_view_boolean("indtrainbackwards.checkbox", slot.backwards);
    window->set_view_enabled("indtrainremovefromtrack.checkbox", true);
    window->set_view_boolean("indtrainremovefromtrack.checkbox", slot.removed_from_track);
    window->set_view_enabled("indtrainstartblock.combobox", true);
    std::int32_t block_index = 0;
    if (!slot.removed_from_track) {
        auto combo = find_combo_box_view("indtrainstartblock.combobox");
        if (combo.get() != nullptr) {
            auto const count = static_cast<std::int32_t>(combo->list->items.size());
            for (std::int32_t index = 1; index < count; ++index) {
                auto item = combo->list->item(index);
                if (item->text == slot.name) {
                    block_index = index;
                    break;
                }
            }
        }
    }
    window->set_view_integer("indtrainstartblock.combobox", block_index);
    window->set_view_enabled("indtrainstartblock.combobox", !slot.removed_from_track);
    individual_controls_ready = true;
    car_choices_ready = true;
}

void CoasterPropertiesDialog::update_style_preview(engine::JobState* job, engine::FilePath const* path) {
    auto image = find_image_view("stylepreview.image");
    if (image.get() == nullptr) {
        return;
    }
    auto const width = image->rect.width;
    auto const height = image->rect.height;
    if (!(width >= 1 && height > 0)) {
        return;
    }
    auto bitmap = engine::load_bitmap(*job, *path);
    if (bitmap.get() == nullptr) {
        return;
    }
    engine::BitmapSize const size{.width = width, .height = height};
    bitmap->resize(size, true, true);
    auto scaled = engine::gui::make_image_bitmap(bitmap.get(), false);
    image->set_image(scaled.get());
}

void CoasterPropertiesDialog::handle_style_selection() {
    engine::JobState job;
    auto tree = find_tree_view("styles.tree");
    if (tree.get() != nullptr) {
        auto const index = tree->selected_index();
        if (index != -1) {
            auto item = tree->item_at_index(index);
            if (item.get() != nullptr) {
                auto user = item->retained_user_object();
                auto* const holder = user.get() == nullptr
                                         ? nullptr
                                         : dynamic_cast<CoasterStyleEmbeddedInRefObject*>(user.get());
                if (holder != nullptr && holder->style != nullptr) {
                    auto const style = holder->style;
                    select_style(style);
                    ASSERT(style.get() == selected_style.get());
                    style_option_count = std::min(style->car_texture_count(), MAXIMUM_STYLE_OPTION_COUNT);
                    set_view_text_string("stylename.label", &style->name);
                    set_view_text_string("stylecomment.label", &style->comment);
                    fill_train_and_car_choices();
                    load_individual_controls();
                    fill_spine_color_schemes();
                    auto const& preview = style->preview;
                    auto const first_character = preview.text.empty() ? '\0' : preview.text.front();
                    if (first_character == '/' || preview.protocol_separator() != -1) {
                        update_style_preview(&job, &preview);
                    } else {
                        engine::FilePath joined{style->data_folder.text};
                        joined.append_path(preview);
                        update_style_preview(&job, &joined);
                    }
                }
            }
        }
    }
    for (std::uint32_t option = 0; option != style_option_total; ++option) {
        std::array<char, OPTION_NAME_BUFFER_SIZE> identifier;
        std::snprintf(identifier.data(), identifier.size(), "styleoption%d.checkbox", static_cast<std::int32_t>(option));
        auto checked = false;
        get_view_boolean(identifier.data(), &checked);
        std::string name;
        std::string text;
        auto exists = false;
        if (selected_style != nullptr && selected_style->option_texts(option, &name, &text)) {
            exists = true;
            auto const& strings = data->style_option_names;
            if (std::find(strings.begin(), strings.end(), name) != strings.end()) {
                checked = true;
            }
        }
        set_view_visible(identifier.data(), exists);
        if (exists) {
            set_view_boolean(identifier.data(), checked);
            if (!text.empty()) {
                set_view_text_string(identifier.data(), &text);
            }
        }
    }
    fill_wear_and_rail_types();
    update_friction_controls();
    update_spline_position_offsets();
}

bool CoasterPropertiesDialog::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* event) {
    using engine::gui::ViewEvent;
    auto& train_setup = data->train_setup;
    switch (static_cast<ViewEvent>(event->type)) {
    case ViewEvent::boolean_value_changed:
        if (source->has_identifier("indtrainbackwards.checkbox") || source->has_identifier("indtrainremovefromtrack.checkbox")) {
            store_individual_controls();
            return true;
        }
        return false;
    case ViewEvent::integer_value_changed:
        if (source->has_identifier("numtrains.textfield")) {
            auto const limited = std::min(event->argument, MAXIMUM_TRAIN_COUNT);
            train_setup.train_count = static_cast<std::uint8_t>(limited > 0 ? limited : 0);
            fill_train_and_car_choices();
            return true;
        }
        if (source->has_identifier("carspertrain.textfield")) {
            auto const limited = std::min(event->argument, MAXIMUM_CAR_COUNT);
            train_setup.cars_per_train = static_cast<std::uint8_t>(limited > 1 ? limited : 1);
            fill_train_and_car_choices();
            return true;
        }
        if (source->has_identifier("splinepostype.combobox")) {
            update_spline_position_offsets();
            return true;
        }
        if (source->has_identifier("frictionmodel.combobox")) {
            update_friction_controls();
            return true;
        }
        return false;
    case ViewEvent::numeric_value_changed:
        if (source->has_identifier("4dangle1.textfield")) {
            data->four_dimensional[0] = engine::gui::object_event_number(event);
            update_four_dimensional_range();
            return true;
        }
        return false;
    case ViewEvent::string_value_changed:
        if (source->has_identifier("name.textfield")) {
            update_entity_name();
            return true;
        }
        return false;
    case ViewEvent::selection_changed:
        if (source->has_identifier("scripts.list")) {
            auto path = park_file_path();
            data->script_collection.update_script_buttons(this, path, true);
            return true;
        }
        return false;
    case ViewEvent::item_double_clicked:
        if (source->has_identifier("scripts.list")) {
            auto path = park_file_path();
            data->script_collection.edit_selected_script(this, "Park Base", path);
            return true;
        }
        return false;
    case ViewEvent::combo_selection_changed:
        if (source->has_identifier("indtrain.combobox")) {
            selected_train = event->argument;
            load_individual_controls();
            return true;
        }
        if (source->has_identifier("indcar.combobox")) {
            selected_car = event->argument;
            if (!has_zero_car_in(selected_style) && event->argument != -1) {
                selected_car = event->argument + 1;
            }
            load_individual_controls();
            return true;
        }
        if (source->has_identifier("indtrainstartblock.combobox")) {
            store_individual_controls();
            return true;
        }
        return false;
    case ViewEvent::tree_selection_changed:
        if (source->has_identifier("styles.tree")) {
            handle_style_selection();
            return true;
        }
        return false;
    default:
        return false;
    }
}

bool CoasterPropertiesDialog::handle_pressed(engine::gui::GUIObject* source) {
    auto const edits_train = source->has_identifier("indtrainsetup.button");
    if (edits_train || source->has_identifier("indcarsetup.button")) {
        auto const first_car = first_car_index(selected_style);
        if (selected_train == -1) {
            return true;
        }
        auto& train_setup = data->train_setup;
        if (selected_train >= train_setup.train_count) {
            return true;
        }
        if (selected_car < first_car || selected_car > train_setup.cars_per_train) {
            return true;
        }
        auto* const created = new IndividualCarSetupDialog(style_option_count);
        engine::IntrusivePointer<IndividualCarSetupDialog> const sub_dialog{created};
        auto& slot = train_slot(selected_train);
        auto& source_setup = edits_train ? slot.train_setup : slot.cars[static_cast<std::size_t>(selected_car)];
        auto& edited = created->setup;
        edited.assign(source_setup);
        apply_setup_colors(&edited, false);
        if (edits_train) {
            apply_setup_colors(&created->inherited_setup, true);
        } else {
            edited.colors.merge(slot.train_setup.colors, false);
            created->inherited_setup.assign(slot.train_setup);
            apply_setup_colors(&created->inherited_setup, false);
        }
        if (selected_style != nullptr) {
            auto const& shape = selected_style->train_shape;
            if (shape.has_accent_color) {
                created->accent_color_title = shape.accent_color_title;
            }
            if (shape.has_second_accent_color) {
                created->second_accent_color_title = shape.second_accent_color_title;
            }
            if (shape.has_wheel_color) {
                created->wheel_color_title = shape.wheel_color_title;
            }
            if (shape.has_second_wheel_color) {
                created->second_wheel_color_title = shape.second_wheel_color_title;
            }
            if (shape.has_floor_color) {
                created->floor_color_title = shape.floor_color_title;
            }
        }
        if (created->run_modal() == engine::gui::DialogResult::accepted) {
            source_setup.assign(edited);
        }
        store_individual_controls();
        return true;
    }
    if (source->has_identifier("addscriptdesc.button")) {
        auto path = park_file_path();
        data->script_collection.add_description(this, "Park Base", path);
        return true;
    }
    if (source->has_identifier("addscriptdescfile.button")) {
        auto path = park_file_path();
        data->script_collection.add_description_file(this, "Park Base", path);
        return true;
    }
    if (source->has_identifier("removescript.button")) {
        auto path = park_file_path();
        data->script_collection.remove_selected_script(this, path);
        return true;
    }
    if (source->has_identifier("scriptsettings.button")) {
        edit_script_settings();
        return true;
    }
    return false;
}

void CoasterPropertiesDialog::apply_setup_colors(CarSetup* setup, bool all_colors) {
    auto& colors = setup->colors;
    auto const take = [&](char const* field, engine::PackedColor& color, std::uint32_t part) {
        if (all_colors || (colors.enabled_colors & part) == 0) {
            get_view_color(field, &color.channels);
        }
    };
    take("car.colorfield", colors.car, StyleColors::CAR);
    take("seat.colorfield", colors.seat, StyleColors::SEAT);
    take("harness.colorfield", colors.harness, StyleColors::HARNESS);
    take("bogie.colorfield", colors.bogie, StyleColors::BOGIE);
    take("chassis.colorfield", colors.chassis, StyleColors::CHASSIS);
    take("accent.colorfield", colors.accent, StyleColors::ACCENT);
    take("accent2.colorfield", colors.second_accent, StyleColors::SECOND_ACCENT);
    take("wheel.colorfield", colors.wheel, StyleColors::WHEEL);
    take("wheel2.colorfield", colors.second_wheel, StyleColors::SECOND_WHEEL);
    take("floor.colorfield", colors.floor, StyleColors::FLOOR);
}
}
