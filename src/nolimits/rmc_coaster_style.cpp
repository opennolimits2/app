#include "nolimits/rmc_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster_style_car_modules.hpp"
#include "nolimits/coaster_style_trains.hpp"
#include "nolimits/track_slot_modules.hpp"
#include "nolimits/track_style.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>

namespace nolimits {
SlotModuleLists RMCCoasterStyle::load_car_modules(engine::JobState*, OptionNames const*, std::int32_t car_index,
                                                    std::int32_t car_count) const {
    SlotModuleLists lists;
    if (car_index == 0) {
        lists.emplace_module(engine::FilePath("rmc_common_zerocar"));
        return lists;
    }
    lists.emplace_module(engine::FilePath("rmc_common_car"));
    auto const launch = style_variant;
    if (car_count - 1 == car_index) {
        if (launch) {
            lists.emplace_module(engine::FilePath("rmc_launch/rmc_magnets"));
            lists.emplace_module(engine::FilePath("rmc_launch/rmc_headrest"));
        } else {
            lists.emplace_module(engine::FilePath("rmc_standard/rmc_std_brakefin"));
        }
        if (car_count == 2) {
            lists.emplace_module(engine::FilePath("rmc_coupler/rmc_coupler_front"));
        } else {
            lists.emplace_module(engine::FilePath("rmc_coupler/rmc_coupler"));
        }
        lists.emplace_module(engine::FilePath("rmc_coupler/rmc_rear_bumper"));
        return lists;
    }
    if (car_index == 1) {
        lists.emplace_module(engine::FilePath("rmc_coupler/rmc_coupler_front"));
    } else {
        lists.emplace_module(engine::FilePath("rmc_coupler/rmc_coupler"));
    }
    if (launch) {
        lists.emplace_module(engine::FilePath("rmc_launch/rmc_magnets"));
        lists.emplace_module(engine::FilePath("rmc_launch/rmc_headrest"));
        return lists;
    }
    lists.emplace_module(engine::FilePath("rmc_standard/rmc_std_brakefin"));
    return lists;
}

std::unique_ptr<NLTrain> RMCCoasterStyle::create_train(std::uint8_t car_count) {
    return create_balanced_train(car_count,
                                 {.first_car_index = 0,
                                  .first_gear_index = 0,
                                  .second_gear_index = 1,
                                  .pivot_height = 0.23,
                                  .coupling_distance = 0.19,
                                  .first_gear_offset = 1.7526,
                                  .gear_offset_step = 1.9558});
}

void RMCCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_triangle_wheel_gear_edit_objects(stack, gear, gear_index, gear_count);
}

engine::FilePath RMCCoasterStyle::style_file_name() const {
    return engine::FilePath(!style_variant ? "rmc/coasterstyle_rmc1.xml" : "rmc/coasterstyle_rmc2.xml");
}

void RMCCoasterStyle::complete_loading() {
    train_shape.default_harness_sound = HarnessSound::hydraulic;
}
}
