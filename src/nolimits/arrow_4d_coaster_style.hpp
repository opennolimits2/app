#pragma once

#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "nolimits/coaster_style.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
struct Arrow4DCoasterStyle : CoasterStyle {
    using CoasterStyle::CoasterStyle;

    static double four_dimensional_offset(double parameter, double center);
    void apply_four_dimensional_rotation(double parameter, double center, engine::Matrix4x3rm<float>& frame) const override;
    void add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const override;
    void add_car_edit_objects(EditObjectMatrixStack* stack, Car const* car, std::uint64_t car_index, std::uint64_t car_count) const override;
    engine::FilePath car_object_name(std::int32_t car_index, std::int32_t car_count) const override;
    engine::FilePath gear_object_name(std::int32_t car_index, std::int32_t car_count) const override;
    void station_platform_parts(std::int32_t car_count, std::vector<StationPlatformPart>& parts) const override;
    double mapped_four_dimensional_parameter(double parameter, double center) const override;
    engine::FilePath style_file_name() const override;
    void complete_loading() override;
};
}
