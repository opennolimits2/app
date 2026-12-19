#pragma once

#include "engine/file_path.hpp"
#include "nolimits/coaster_style.hpp"

#include <cstdint>
#include <memory>

namespace nolimits {
struct MackXtremeSpinnerCoasterStyle : CoasterStyle {
    using CoasterStyle::CoasterStyle;

    void add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const override;
    engine::FilePath car_modules_file_name(std::int32_t car_index, std::int32_t car_count) const override;
    engine::FilePath gear_modules_file_name(std::int32_t car_index, std::int32_t car_count) const override;
    bool apply_default_colors(CoasterStyleSettings* settings) const override;
    engine::FilePath style_file_name() const override;
    void complete_loading() override;
    std::unique_ptr<NLTrain> create_train(std::uint8_t car_count) override;
};
}
