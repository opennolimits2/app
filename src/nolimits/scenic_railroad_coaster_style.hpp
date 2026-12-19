#pragma once

#include "engine/file_path.hpp"
#include "nolimits/coaster_style.hpp"

#include <cstdint>
#include <memory>

namespace nolimits {
struct ScenicRailroadCoasterStyle : CoasterStyle {
    using CoasterStyle::CoasterStyle;

    engine::FilePath car_modules_file_name(std::int32_t car_index, std::int32_t car_count) const override;
    engine::FilePath gear_modules_file_name(std::int32_t car_index, std::int32_t car_count) const override;
    engine::FilePath style_file_name() const override;
    void complete_loading() override;
    std::unique_ptr<NLTrain> create_train(std::uint8_t car_count) override;
};
}
