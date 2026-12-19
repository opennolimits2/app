#pragma once

#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style_settings.hpp"
#include "nolimits/script_collection.hpp"
#include "nolimits/train_setup.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {

struct NLCoaster;
struct CoasterPropertiesState;
struct NLSection;

struct CoasterTrackSummary {
    double driven_section_length = 0;
    double lowest_height = 0;
    double highest_height = 0;
    double total_section_length = 0;
    double maximum_speed = 0;
    double height_range = 0;
    double maximum_clearance = 0;
    double maximum_drop = 0;
    std::array<double, 6> sample_extents{};
};

struct CoasterPropertiesDialogData {
    std::string name;
    std::string style_name;
    CoasterStyleSettings style_settings;
    std::int32_t heartline_offset_source = -1;
    OperatingMode operating_mode = OperatingMode::standard;
    HarnessSound harness_sound = HarnessSound::style;
    bool mute_trains_roll = false;
    std::array<double, 2> displayed_heartline_offset{};
    std::array<double, 2> custom_friction{};
    std::array<double, 2> four_dimensional;
    std::int32_t friction_model_type = 4;
    std::int32_t friction_bogie_count = 0;
    std::int32_t style_id;
    bool style_fixes_car_count = false;
    std::vector<std::string> style_option_names;
    TrainSetup train_setup;
    CoasterTrackSummary track_summary;
    ScriptCollection script_collection;

    CoasterPropertiesDialogData();
    void fill_from(CoasterPropertiesState const& original, NLCoaster& coaster);
    bool run_dialog(std::vector<NLSection*> const* sections);
};
}
