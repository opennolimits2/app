#include "nolimits/morgan_wooden_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster_style_trains.hpp"
#include "nolimits/track_style.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>

namespace nolimits {
std::unique_ptr<NLTrain> MorganWoodenCoasterStyle::create_train(std::uint8_t car_count) {
    return create_balanced_train(car_count,
                                 {.first_car_index = 1,
                                  .first_gear_index = 1,
                                  .second_gear_index = 1,
                                  .pivot_height = 0.264,
                                  .coupling_distance = 0.09,
                                  .first_gear_offset = 1.79,
                                  .gear_offset_step = 1.9});
}

void MorganWoodenCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_triangle_wheel_gear_edit_objects(stack, gear, gear_index, gear_count);
}

engine::FilePath MorganWoodenCoasterStyle::style_file_name() const {
    return engine::FilePath("morgan_trailered4/coasterstyle.xml");
}

engine::FilePath MorganWoodenCoasterStyle::gear_object_name(std::int32_t, std::int32_t) const {
    return {};
}

engine::FilePath MorganWoodenCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_index == 1) {
        return engine::FilePath("mgleadc");
    }
    if (car_index == 0) {
        return engine::FilePath("mggearf");
    }
    if (car_count - 1 != car_index) {
        return engine::FilePath("mgmiddlec");
    }
    return engine::FilePath("mgrearc");
}

void MorganWoodenCoasterStyle::complete_loading() {
    train_shape.apply_wooden_friction_parameters();
    train_shape.rolling_sound_type = RollingSoundType::wooden;
}
}
