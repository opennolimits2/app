#pragma once

#include "nolimits/coaster_style.hpp"

#include <cstdint>

namespace nolimits {
struct VekomaMK711BaseCoasterStyle : CoasterStyle {
    using CoasterStyle::CoasterStyle;

    bool apply_default_colors(CoasterStyleSettings* settings) const override;
    void complete_loading() override;
    SlotModuleLists load_car_modules(engine::JobState* job_state, OptionNames const* options, std::int32_t car_index, std::int32_t car_count) const override;
    SlotModuleLists load_gear_modules(engine::JobState* job_state, OptionNames const* options, std::int32_t car_index, std::int32_t car_count) const override;
};
}
