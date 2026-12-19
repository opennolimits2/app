#include "nolimits/coaster_properties_state.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/coaster_properties_dialog.hpp"
#include "nolimits/coaster_properties_dialog_data.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/main_run.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
double CoasterPropertiesState::propagating_maximum_with_zero(double value) {
    if (value != value) {
        return value;
    }
    return value > 0.0 ? value : 0.0;
}

CoasterPropertiesState::CoasterPropertiesState() : train_setup() {}

void CoasterPropertiesState::fill_original_state(NLCoaster const& coaster) {
    style_id = static_cast<std::int32_t>(coaster.style->style_id);
    name = coaster.name();
    style_name = coaster.style_name();
    style_settings.assign(coaster.style_settings);
    heartline_offset_source = coaster.heartline_offset_source;
    operating_mode = coaster.operating_mode;
    friction_model_type = coaster.friction_model_type;
    harness_sound = coaster.harness_sound;
    mute_trains_roll = coaster.mute_trains_roll;
    custom_heartline_offset = {coaster.custom_heartline_offset.x, coaster.custom_heartline_offset.y};
    train_setup.assign(coaster.train_setup());
    script_collection.assign(coaster.script_collection);
    if (&style_option_names != &coaster.style_option_names) {
        assign_coaster_style_option_names(style_option_names, coaster.style_option_names.data(),
                                          coaster.style_option_names.data() + coaster.style_option_names.size());
    }
    coaster.get_custom_friction(custom_friction[0], custom_friction[1]);
    four_dimensional = {coaster.four_dimensional_center, coaster.default_four_dimensional_parameter};
}

void CoasterPropertiesState::collect_edited_state(CoasterPropertiesDialogData const& data) {
    style_id = data.style_id;
    name = data.name;
    style_name = data.style_name;
    style_settings.assign(data.style_settings);
    heartline_offset_source = static_cast<HeartlineOffsetSource>(data.heartline_offset_source);
    operating_mode = data.operating_mode;
    if (&style_option_names != &data.style_option_names) {
        assign_coaster_style_option_names(style_option_names, data.style_option_names.data(),
                                          data.style_option_names.data() + data.style_option_names.size());
    }
    friction_model_type = static_cast<FrictionModelType>(data.friction_model_type);
    harness_sound = data.harness_sound;
    mute_trains_roll = data.mute_trains_roll;
    auto const heartline_x = unit_system().get()->length_from_unit(data.displayed_heartline_offset[0]);
    auto const heartline_y = unit_system().get()->length_from_unit(data.displayed_heartline_offset[1]);
    custom_heartline_offset = {heartline_x, heartline_y};
    train_setup.assign(data.train_setup);
    script_collection.assign(data.script_collection);
    custom_friction = {propagating_maximum_with_zero(data.custom_friction[0]), propagating_maximum_with_zero(data.custom_friction[1])};
    four_dimensional = data.four_dimensional;
}

std::uint8_t CoasterPropertiesState::differs_from_original(CoasterPropertiesState const& original) const {
    std::uint8_t differs = 0;
    if (style_id != original.style_id) {
        differs = 1;
    }
    if (!style_settings.equals(original.style_settings)) {
        differs = 1;
    }
    if (heartline_offset_source != original.heartline_offset_source) {
        differs = 1;
    }
    if (operating_mode != original.operating_mode) {
        differs = 1;
    }
    if (style_option_names != original.style_option_names) {
        differs = 1;
    }
    if (custom_heartline_offset[0] != original.custom_heartline_offset[0] ||
        custom_heartline_offset[1] != original.custom_heartline_offset[1]) {
        differs = 1;
    }
    if (!train_setup.equals(original.train_setup)) {
        differs = 1;
    }
    if (four_dimensional[0] != original.four_dimensional[0] || four_dimensional[1] != original.four_dimensional[1]) {
        differs = 1;
    }
    return differs;
}
}
