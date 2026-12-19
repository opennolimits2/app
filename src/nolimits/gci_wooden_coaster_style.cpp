#include "nolimits/gci_wooden_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster_style_trains.hpp"
#include "nolimits/track_style.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>

namespace nolimits {
std::unique_ptr<NLTrain> GCIWoodenCoasterStyle::create_train(std::uint8_t car_count) {
    return create_balanced_train(car_count,
                                 {.first_car_index = 0,
                                  .first_gear_index = 0,
                                  .second_gear_index = 1,
                                  .pivot_height = 0.23,
                                  .coupling_distance = 0.19,
                                  .first_gear_offset = 1.016,
                                  .gear_offset_step = 1.1176});
}

void GCIWoodenCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_triangle_wheel_gear_edit_objects(stack, gear, gear_index, gear_count);
}

engine::FilePath GCIWoodenCoasterStyle::style_file_name() const {
    return engine::FilePath("gci_mf/coasterstyle.xml");
}

engine::FilePath GCIWoodenCoasterStyle::gear_object_name(std::int32_t, std::int32_t) const {
    return {};
}

engine::FilePath GCIWoodenCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_index == 1) {
        return engine::FilePath("gcifrontcar");
    }
    if (car_index == 0) {
        return engine::FilePath("gcilead");
    }
    if (car_count - 1 != car_index) {
        return engine::FilePath("gcicar");
    }
    return engine::FilePath("gcirearcar");
}

void GCIWoodenCoasterStyle::complete_loading() {
    train_shape.apply_wooden_friction_parameters();
    train_shape.rolling_sound_type = RollingSoundType::wooden;
}
}
