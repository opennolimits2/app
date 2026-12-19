#pragma once

#include "engine/file_path.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/coaster_styles.hpp"

#include <cstdint>
#include <memory>

namespace nolimits {
struct BTSSpikeVerticalCoasterStyle : CoasterStyle {
    using CoasterStyle::CoasterStyle;

    SpikeVerticalSpinEngine spin_engine;

    void add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const override;
    void add_car_edit_objects(EditObjectMatrixStack* stack, Car const* car, std::uint64_t car_index, std::uint64_t car_count) const override;
    engine::FilePath car_object_name(std::int32_t car_index, std::int32_t car_count) const override;
    engine::FilePath gear_object_name(std::int32_t car_index, std::int32_t car_count) const override;
    void load_extra_objects() override;
    engine::FilePath style_file_name() const override;
    void complete_loading() override;
    std::unique_ptr<NLTrain> create_train(std::uint8_t car_count) override;
};
}
