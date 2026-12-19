#include "nolimits/scenic_railroad_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "engine/vector.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/main_run.hpp"

#include <cstdint>

namespace nolimits {
void ScenicRailroadCoasterStyle::complete_loading() {
    data_folder = nolimits2_resource_path();
    data_folder.append_component("scenicrailroad");
    train_shape.rolling_sound_type = RollingSoundType::scenic_railroad;
    train_shape.default_train_style = TrainStyle::scenic_railroad;
    train_shape.default_train_sound_set = TrainSoundSet::scenic;
    train_shape.relative_ride_exit = true;
    train_shape.ride_exit_offset.x = 0;
    train_shape.ride_exit_offset.y = 0;
    train_shape.ride_exit_offset.z = -0.2f;
    train_shape.no_look_ahead_view = true;
}

engine::FilePath ScenicRailroadCoasterStyle::style_file_name() const {
    return engine::FilePath("scenicrailroad/coasterstyle.xml");
}

engine::FilePath ScenicRailroadCoasterStyle::car_modules_file_name(std::int32_t car_index, std::int32_t car_count) const {
    if (car_index == 1) {
        return engine::FilePath("tender.xml");
    }
    if (car_index == 0) {
        return engine::FilePath("lok.xml");
    }
    if (car_index + 1 != car_count) {
        return engine::FilePath("passengercar_car.xml");
    }
    return engine::FilePath("passengercar_lastcar.xml");
}

engine::FilePath ScenicRailroadCoasterStyle::gear_modules_file_name(std::int32_t car_index, std::int32_t) const {
    if (car_index == 2) {
        return engine::FilePath("coupler_double.xml");
    }
    if (car_index == 1) {
        return {};
    }
    if (car_index == 0) {
        return engine::FilePath("front_bogie.xml");
    }
    if (3 <= car_index && car_index <= 4) {
        return engine::FilePath("tender_bogie.xml");
    }
    if (car_index % 3 == 2) {
        return engine::FilePath("coupler_double.xml");
    }
    return engine::FilePath("passengercar_bogie.xml");
}
}
