#include "nolimits/gerstlauer_bobsled_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster_style_trains.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/train_assembly.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>

namespace nolimits {
std::unique_ptr<NLTrain> GerstlauerBobsledCoasterStyle::create_train(std::uint8_t car_count) {
    return create_simple_steering_coupled_train(car_count,
                                                {.make_car = &make_back_balanced_car,
                                                 .coupler_gap = 0.9,
                                                 .coupler_run = 0.9,
                                                 .first_coupling_offset = -1.7,
                                                 .second_coupling_offset = 0.56});
}

void GerstlauerBobsledCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_triangle_wheel_gear_edit_objects_except_third_gears(stack, gear, gear_index, gear_count);
}

engine::FilePath GerstlauerBobsledCoasterStyle::style_file_name() const {
    return engine::FilePath("gerst_bobsled/coasterstyle.xml");
}

engine::FilePath GerstlauerBobsledCoasterStyle::car_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("bobsledcar");
}

engine::FilePath GerstlauerBobsledCoasterStyle::gear_object_name(std::int32_t car_index, std::int32_t) const {
    if (car_index % 3 != 2) {
        return engine::FilePath("bobsledgear_back");
    }
    return engine::FilePath("gerstbobsledcoupler");
}
}
