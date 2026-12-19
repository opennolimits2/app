#include "nolimits/premier_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster_style_trains.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/train_assembly.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>

namespace nolimits {
std::unique_ptr<NLTrain> PremierCoasterStyle::create_train(std::uint8_t car_count) {
    return create_simple_steering_coupled_train(car_count,
                                                {.make_car = &make_back_balanced_car,
                                                 .coupler_gap = 0.52,
                                                 .coupler_run = 0.6,
                                                 .first_coupling_offset = -1.65,
                                                 .second_coupling_offset = 0.37});
}

void PremierCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_gear_edit_objects_except_third_gears(stack, gear, gear_index, gear_count);
}

engine::FilePath PremierCoasterStyle::style_file_name() const {
    return engine::FilePath("premier_limlaunched/coasterstyle.xml");
}

engine::FilePath PremierCoasterStyle::gear_object_name(std::int32_t car_index, std::int32_t) const {
    if (car_index % 3 != 2) {
        return engine::FilePath("limlaunchedwheel");
    }
    return engine::FilePath("limlaunchedcoupler");
}

engine::FilePath PremierCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_index == 0) {
        return engine::FilePath("limlaunchedlead");
    }
    if (car_count - 1 != car_index) {
        return engine::FilePath("limlaunchedmiddle");
    }
    return engine::FilePath("limlaunchedrear");
}
}
