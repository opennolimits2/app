#pragma once

#include "engine/file_path.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/vekoma_mk711_base_coaster_style.hpp"

#include <cstdint>

namespace nolimits {
struct VekomaMK711LaunchCoasterStyle : VekomaMK711BaseCoasterStyle {
    using VekomaMK711BaseCoasterStyle::VekomaMK711BaseCoasterStyle;

    void add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const override;
    void add_car_edit_objects(EditObjectMatrixStack* stack, Car const* car, std::uint64_t car_index, std::uint64_t car_count) const override;
    engine::FilePath style_file_name() const override;
};
}
