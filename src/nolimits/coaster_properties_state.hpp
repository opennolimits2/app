#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style_settings.hpp"
#include "nolimits/script_collection.hpp"
#include "nolimits/train_setup.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
struct CoasterPropertiesDialogData;

struct CoasterPropertiesState {
    std::string name;
    std::string style_name;
    CoasterStyleSettings style_settings;
    OperatingMode operating_mode = OperatingMode::standard;
    FrictionModelType friction_model_type = FrictionModelType::low_air_drag;
    HeartlineOffsetSource heartline_offset_source = HeartlineOffsetSource::center_of_rails;
    HarnessSound harness_sound = HarnessSound::style;
    bool mute_trains_roll = false;
    std::array<double, 2> custom_heartline_offset;
    std::array<double, 2> custom_friction;
    std::array<double, 2> four_dimensional;
    TrainSetup train_setup;
    ScriptCollection script_collection;
    std::vector<std::string> style_option_names;
    std::int32_t style_id = 0;

    CoasterPropertiesState();
    void fill_original_state(NLCoaster const& coaster);
    void collect_edited_state(CoasterPropertiesDialogData const& data);
    std::uint8_t differs_from_original(CoasterPropertiesState const& original) const;

private:
    static double propagating_maximum_with_zero(double value);
};
}
