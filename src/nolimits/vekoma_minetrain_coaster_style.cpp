#include "nolimits/vekoma_minetrain_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster_style_car_edit_objects.hpp"
#include "nolimits/coaster_style_trains.hpp"
#include "nolimits/edit_object_matrix_stack.hpp"
#include "nolimits/gear.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/train_assembly.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>

namespace nolimits {
void VekomaMinetrainCoasterStyle::add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index,
                                                          std::uint64_t gear_count) const {
    auto const index = static_cast<std::int32_t>(gear_index);
    if (index == 1 || index == 2) {
        return;
    }
    if ((index - 4) % 3 == 0) {
        return;
    }
    add_triangle_wheel_gear_edit_objects(stack, gear, gear_index, gear_count);
}

std::unique_ptr<NLTrain> VekomaMinetrainCoasterStyle::create_train(std::uint8_t car_count) {
    static constexpr std::array LOCO_GEAR_SPACINGS = {0.56, 0.56,
                                                      0x1.1eb851eb851eap-1};
    return create_ptc_train(car_count,
                            {.make_car = &make_front_balanced_car,
                             .pivot_height = 0.05,
                             .gear_spacing = 1.68,
                             .coupler_gap = 0.8,
                             .coupler_run = 0.8,
                             .first_coupling_offset = -0.4,
                             .second_coupling_offset = 2.08,
                             .first_car_gear_spacings = &LOCO_GEAR_SPACINGS});
}

void VekomaMinetrainCoasterStyle::add_car_edit_objects(EditObjectMatrixStack* stack, Car const* car, std::uint64_t car_index, std::uint64_t car_count) const {
    add_vekoma_minetrain_car_edit_objects(this, stack, car, car_index, car_count);
}

engine::FilePath VekomaMinetrainCoasterStyle::style_file_name() const {
    return engine::FilePath("vek_minetrain/coasterstyle.xml");
}

engine::FilePath VekomaMinetrainCoasterStyle::car_object_name(std::int32_t car_index, std::int32_t) const {
    if (car_index == 0) {
        return engine::FilePath("vekminetrain_engine");
    }
    return engine::FilePath("vekminetrain_car");
}

engine::FilePath VekomaMinetrainCoasterStyle::gear_object_name(std::int32_t car_index, std::int32_t) const {
    if (car_index == 3 || car_index == 0) {
        return engine::FilePath("vekminetrain_bogey");
    }
    if (1 <= car_index && car_index <= 2) {
        return engine::FilePath("vekmine_big_bogey");
    }
    if (car_index < 4) {
        return {};
    }
    if ((car_index - 4) % 3 == 0) {
        return engine::FilePath("vekminetrain_coupler");
    }
    return engine::FilePath("vekminetrain_bogey");
}
}
