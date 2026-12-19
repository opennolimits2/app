#include "nolimits/vekoma_minetrain_wo_loco_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster_style_car_edit_objects.hpp"
#include "nolimits/coaster_style_trains.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/train_assembly.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>

namespace nolimits {
std::unique_ptr<NLTrain> VekomaMinetrainWOLocoCoasterStyle::create_train(std::uint8_t car_count) {
    return create_ptc_train(car_count,
                            {.make_car = &make_front_balanced_car,
                             .pivot_height = 0.05,
                             .gear_spacing = 1.68,
                             .coupler_gap = 0.8,
                             .coupler_run = 0.8,
                             .first_coupling_offset = -0.4,
                             .second_coupling_offset = 2.08,
                             .first_car_gear_spacings = nullptr});
}

void VekomaMinetrainWOLocoCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const {
    add_triangle_wheel_gear_edit_objects_except_third_gears(stack, gear, gear_index, gear_count);
}

void VekomaMinetrainWOLocoCoasterStyle::add_car_edit_objects(EditObjectMatrixStack* stack, Car const* car, std::uint64_t car_index, std::uint64_t car_count) const {
    add_vekoma_minetrain_car_edit_objects(this, stack, car, car_index, car_count);
}

engine::FilePath VekomaMinetrainWOLocoCoasterStyle::style_file_name() const {
    return engine::FilePath("vek_minetrain/coasterstyle_woloco.xml");
}

engine::FilePath VekomaMinetrainWOLocoCoasterStyle::car_object_name(std::int32_t, std::int32_t) const {
    return engine::FilePath("vekminetrain_car");
}

engine::FilePath VekomaMinetrainWOLocoCoasterStyle::gear_object_name(std::int32_t car_index, std::int32_t) const {
    if (car_index % 3 != 2) {
        return engine::FilePath("vekminetrain_bogey");
    }
    return engine::FilePath("vekminetrain_coupler");
}
}
