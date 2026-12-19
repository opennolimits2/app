#include "nolimits/maurer_x_train_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/settings.hpp"

#include <cstdint>

namespace nolimits {
engine::FilePath MaurerXTrainCoasterStyle::style_file_name() const {
    return engine::FilePath("maurer_xtrain_style.xml");
}

void MaurerXTrainCoasterStyle::complete_loading() {
    CoasterStyle::complete_loading();
    train_shape.has_chassis_color = true;
}

engine::FilePath MaurerXTrainCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t) const {
    if (car_index == 1) {
        return engine::FilePath("xtrain_front");
    }
    if (car_index != 0) {
        return engine::FilePath("xtrain_car");
    }
    return engine::FilePath("xtrain_zero");
}

engine::FilePath MaurerXTrainCoasterStyle::gear_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("xtrain_bogie");
}

void MaurerXTrainCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index,
                                                       std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}
}
