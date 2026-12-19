#include "nolimits/maurer_x_car_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster_style_trains.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/train_assembly.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>

namespace nolimits {
std::unique_ptr<NLTrain> MaurerXCarCoasterStyle::create_train(std::uint8_t car_count) {
    return create_simple_steering_coupled_train(car_count,
                                                {.make_car = &make_front_balanced_car,
                                                 .coupler_gap = 1.25,
                                                 .coupler_run = 1.25,
                                                 .first_coupling_offset = -0.62,
                                                 .second_coupling_offset = 1.92});
}

engine::FilePath MaurerXCarCoasterStyle::style_file_name() const {
    return engine::FilePath("maurer_xcar/coasterstyle.xml");
}

engine::FilePath MaurerXCarCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_count == 1) {
        return engine::FilePath("xcar_single");
    }
    if (car_index == 0) {
        return engine::FilePath("xcar_front");
    }
    if (car_count - 1 != car_index) {
        return engine::FilePath("xcar_middle");
    }
    return engine::FilePath("xcar_rear");
}

engine::FilePath MaurerXCarCoasterStyle::gear_object_name(std::int32_t car_index, std::int32_t) const {
    if (car_index % 3 != 2) {
        return engine::FilePath("xcar_wheels");
    }
    return engine::FilePath("xcar_coupler");
}

void MaurerXCarCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index,
                                                     std::uint64_t gear_count) const {
    add_standard_gear_edit_objects(stack, gear, gear_index, gear_count);
}
}
